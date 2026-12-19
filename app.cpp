#include "mros2.h"
#include "std_msgs/msg/string.hpp"

#include "cmsis_os.h"
#include "netif.h"
#include "netif_wasm_add.h"  // WASM build: posix netif helper replaced

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <chrono>
#include <atomic>
#include <map>
#include <set>
#include "std_msgs/msg/u_int8_multi_array.hpp"
#include <cartographer_ros_msgs/msg/submap_list.hpp>
#include "cartographer_ros_msgs/msg/submap_query_response.hpp"
#include "service_msgs/msg/SubmapQuery_client.hpp"
#include "sensor_msgs/msg/occupancy_grid.hpp"
// #include "/vm_share/mros2-posix/mros2/mros2_msgs/sensor_msgs/msg/occupancy_grid.hpp"

#include "cartographer/transform/rigid_transform.h" // cartographer::transform::Rigid3d
#include "absl/memory/memory.h"                     //make_unique
#include "cartographer/io/image.h"                  //absl::make_unique<::cartographer::io::SubmapTextures>
#include "cartographer/io/submap_painter.h"
#include "cartographer/mapping/id.h" //using ::cartographer::mapping::SubmapId;

using ::cartographer::io::PaintSubmapSlicesResult;
using ::cartographer::io::SubmapSlice;
using ::cartographer::mapping::SubmapId;

void userCallback(cartographer_ros_msgs::msg::SubmapList *msg)
{
  printf("subscribed msg cartographer_ros_msgs::msg::SubmapList\n");
  // printf("subscribed msg: '%s'\r\n", msg->data.c_str());
  // printf("subscribed msg: 'data.size: %d'\r\n", msg->data.size());
  // printf("subscribed msg: '%d'\r\n", msg->msg_size);
  // printf("subscribed msg: 'data[i]: %d'\r\n", msg->data[1]);
  printf("subscribed msg: 'sec: %d'\r\n", msg->sec);
  printf("subscribed msg: 'nanosec: %d'\r\n", msg->nanosec);
  printf("subscribed msg: 'frame_id: %s'\r\n", msg->frame_id.c_str());

  printf("submap size: %d\n", msg->submap.size());
  for (int i = 0; i < msg->submap.size(); i++)
  {
    printf("submap[%d]:\n", i);
    printf("trajectory_id: %d\n", msg->submap[i].trajectory_id);
    printf("submap_index: %d\n", msg->submap[i].submap_index);
    printf("submap_version: %d\n", msg->submap[i].submap_version);
    printf("pose:\n");
    printf("position_x: %lf\n", msg->submap[i].pose.position.x);
    printf("position_y: %lf\n", msg->submap[i].pose.position.y);
    printf("position_z: %lf\n", msg->submap[i].pose.position.z);
    printf("orientation_x: %lf\n", msg->submap[i].pose.orientation.x);
    printf("orientation_y: %lf\n", msg->submap[i].pose.orientation.y);
    printf("orientation_z: %lf\n", msg->submap[i].pose.orientation.z);
    printf("orientation_w: %lf\n", msg->submap[i].pose.orientation.w);
    printf("is_frozen: %d\n", msg->submap[i].is_frozen);
  }
  // // 20秒ストップ
  // osDelay(20000);
  osDelay(3000);
}

std::function<void(cartographer_ros_msgs::msg::SubmapList *)> handleSubmapList;

void handleSubmapListWrapper(cartographer_ros_msgs::msg::SubmapList *msg)
{
  handleSubmapList(msg);
}

// 出力ファイルの fd。main 冒頭（socket/スレッド起動前＝path_open が安全な時点）で
// 1回だけ open し、DrawAndPublish では write で上書きする。
int g_out_fd = -1;
int g_health_fd = -1;
int g_metrics_fd = -1;
std::mutex g_health_mutex;
std::mutex g_metrics_mutex;

// Keep the transport/service/publish pipeline observable even when an old map
// continues to be written.  Each counter is advanced only after its stage has
// completed, so the last changing counter identifies where processing stopped.
std::atomic<uint64_t> g_submap_list_callbacks{0};
std::atomic<uint64_t> g_service_requests{0};
std::atomic<uint64_t> g_service_replies{0};
std::atomic<uint64_t> g_service_timeouts{0};
std::atomic<uint64_t> g_service_deserialized{0};
std::atomic<uint64_t> g_textures_applied{0};
std::atomic<uint64_t> g_grid_files_written{0};
std::atomic<size_t> g_last_service_reply_bytes{0};
// A sequence identifies one fully applied SubmapList state.  The metrics CSV
// uses it to associate a submap query and a later map write with its input.
std::atomic<uint64_t> g_current_submap_list_seq{0};
// Completion notice for the latency experiments (E2E1, same format as the
// WACE 2026 edge build, tauto1127/occupancy_grid_node_mros2_wasm ca8456c):
// the relay pairs it with the SubmapList by header.stamp.
std::atomic<int32_t> g_current_header_sec{0};
std::atomic<uint32_t> g_current_header_nanosec{0};
std::atomic<uint64_t> g_last_map_ready_submap_list_seq{0};

constexpr size_t kMapReadyPayloadBytes = 64;

std::string MakeMapReadyPayload(const int32_t header_sec,
                                const uint32_t header_nanosec,
                                const uint64_t submap_list_seq)
{
  char prefix[kMapReadyPayloadBytes + 1] = {};
  const int length = snprintf(prefix, sizeof(prefix),
                              "E2E1;%011d;%010u;%020llu;OK;",
                              header_sec, header_nanosec,
                              static_cast<unsigned long long>(submap_list_seq));
  if (length < 0 || static_cast<size_t>(length) > kMapReadyPayloadBytes)
  {
    return {};
  }

  std::string payload(prefix, static_cast<size_t>(length));
  payload.append(kMapReadyPayloadBytes - payload.size(), '_');
  return payload;
}

void WriteMetric(const char *event, uint64_t submap_list_seq,
                 uint32_t request_id, int trajectory_id, int submap_index,
                 size_t value)
{
  if (g_metrics_fd < 0)
  {
    return;
  }

  char row[256];
  const int written = snprintf(
      row, sizeof(row), "%u,%s,%llu,%u,%d,%d,%zu\n",
      static_cast<unsigned>(osKernelGetTickCount()), event,
      static_cast<unsigned long long>(submap_list_seq), request_id,
      trajectory_id, submap_index, value);
  if (written <= 0)
  {
    return;
  }

  std::lock_guard<std::mutex> lock(g_metrics_mutex);
  size_t offset = 0;
  const size_t length = static_cast<size_t>(written);
  while (offset < length)
  {
    const ssize_t n = write(g_metrics_fd, row + offset, length - offset);
    if (n <= 0)
    {
      return;
    }
    offset += static_cast<size_t>(n);
  }
}

void WriteHealthSnapshot(const char *stage)
{
  if (g_health_fd < 0)
  {
    return;
  }

  char health[512];
  const int written = snprintf(
      health, sizeof(health),
      "stage=%s\n"
      "tick_ms=%u\n"
      "submap_list_callbacks=%llu\n"
      "service_requests=%llu\n"
      "service_replies=%llu\n"
      "service_timeouts=%llu\n"
      "service_deserialized=%llu\n"
      "textures_applied=%llu\n"
      "grid_files_written=%llu\n"
      "last_service_reply_bytes=%zu\n",
      stage, static_cast<unsigned>(osKernelGetTickCount()),
      static_cast<unsigned long long>(g_submap_list_callbacks.load()),
      static_cast<unsigned long long>(g_service_requests.load()),
      static_cast<unsigned long long>(g_service_replies.load()),
      static_cast<unsigned long long>(g_service_timeouts.load()),
      static_cast<unsigned long long>(g_service_deserialized.load()),
      static_cast<unsigned long long>(g_textures_applied.load()),
      static_cast<unsigned long long>(g_grid_files_written.load()),
      g_last_service_reply_bytes.load());
  if (written <= 0)
  {
    return;
  }

  std::lock_guard<std::mutex> lock(g_health_mutex);
  lseek(g_health_fd, 0, SEEK_SET);
  ftruncate(g_health_fd, 0);
  size_t offset = 0;
  const size_t length = static_cast<size_t>(written);
  while (offset < length)
  {
    const ssize_t n = write(g_health_fd, health + offset, length - offset);
    if (n <= 0)
    {
      return;
    }
    offset += static_cast<size_t>(n);
  }
  fsync(g_health_fd);
}

/*クラス内変数の定義*/
absl::Mutex mutex_;
std::map<SubmapId, SubmapSlice> submap_slices_ GUARDED_BY(mutex_);
// TextureはSubmapListよりはるかに低頻度で取得する。poseは毎回更新するが、
// 同じ（または古い）versionへのSubmapQueryは送らない。
std::map<SubmapId, int> fetched_submap_versions_ GUARDED_BY(mutex_);
std::map<SubmapId, std::chrono::steady_clock::time_point> last_submap_query_times_
    GUARDED_BY(mutex_);
const std::chrono::milliseconds kSubmapQueryMinInterval(1000);
std::string last_frame_id_;
// rclcpp::Time last_timestamp_;
uint32_t last_timestamp_;
const double resolution_ = 0.05; // lanchファイルでの初期値
const double publish_period_sec_ = 1.0;

// using Rigid3d = cartographer::transform::Rigid3<double>;
cartographer::transform::Rigid3d ToRigid3d(const geometry_msgs::msg::Pose &pose)
{
  return cartographer::transform::Rigid3d({pose.position.x, pose.position.y, pose.position.z},
                                          Eigen::Quaterniond(pose.orientation.w, pose.orientation.x, pose.orientation.y, pose.orientation.z)); // carto依存
}

std::unique_ptr<::cartographer::io::SubmapTextures> FetchSubmapTextures(
    const ::cartographer::mapping::SubmapId &submap_id,
    mros2::Publisher client,
    const std::chrono::milliseconds timeout,
    const uint64_t submap_list_seq)
{
  /*FetchSubmapTextures*/
  // msg初期化
  auto msg_req = service_msgs::msg::SubmapQuery_client();
  // auto msg_req = std::make_shared<::service_msgs::msg::SubmapQuery_client>();

  msg_req.trajectory_id = submap_id.trajectory_id;
  msg_req.submap_index = submap_id.submap_index;
  // msg->submap[i].trajectory_id;
  printf("service client msg: [submap_id] trajectory_id: '%d' + submap_index: '%d'\r\n", submap_id.trajectory_id, submap_id.submap_index);

  uint32_t request_id = 0;
  auto response = client.async_send_request(msg_req, &request_id);
  g_service_requests.fetch_add(1);
  WriteMetric("submap_query_request_sent", submap_list_seq, request_id,
              submap_id.trajectory_id, submap_id.submap_index, 0);
  WriteHealthSnapshot("service_request_sent");
  printf("future.get() start\r\n");
  if (response.wait_for(timeout) != std::future_status::ready)
  {
    g_service_timeouts.fetch_add(1);
    WriteMetric("submap_query_timeout", submap_list_seq, request_id,
                submap_id.trajectory_id, submap_id.submap_index,
                static_cast<size_t>(timeout.count()));
    WriteHealthSnapshot("service_timeout");
    printf("[FetchSubmapTextures] service timeout: request_id=%u timeout_ms=%lld\n",
           request_id, static_cast<long long>(timeout.count()));
    mros2::cancel_service_request(request_id);
    return nullptr;
  }
  printf("future.get() end\r\n");

  cartographer_ros_msgs::msg::SubmapQuery_Response msg_test;
  const std::vector<uint8_t> response_frame = response.get();
  g_service_replies.fetch_add(1);
  g_last_service_reply_bytes.store(response_frame.size());
  WriteMetric("submap_query_response_received", submap_list_seq, request_id,
              submap_id.trajectory_id, submap_id.submap_index,
              response_frame.size());
  WriteHealthSnapshot("service_reply_received");
  if (response_frame.size() < 4)
  {
    printf("[FetchSubmapTextures] invalid service response: size=%zu\n",
           response_frame.size());
    return nullptr;
  }
  msg_test.copyFromBuf(&response_frame[4]);
  g_service_deserialized.fetch_add(1);
  WriteHealthSnapshot("service_reply_deserialized");

  // check status
  if (msg_test.status.code != 0 ||
      msg_test.textures.empty())
  {
    return nullptr;
  }

  /*値の確認する*/
  // // status.code
  // printf("future subscribed msg_test: status:'%d'\r\n", msg_test.status.code);
  // // printf("future subscribed msg_test: status:'%s'\r\n", cartographer_ros_msgs::msg::StatusCode::OK);
  // printf("future subscribed msg_test: status:'%s'\r\n", msg_test.status.message.c_str());
  // // 配列要素分表示
  // printf("future subscribed msg_test: cells[%d]:[\r\n", msg_test.textures[0].cells.size());
  // printf("future subscribed msg_test texture[%d]: %d\r\n", msg_test.textures.size());
  // int size = msg_test.textures[0].cells.size();
  // for (int i = 0; i < size; i++)
  // {
  //   printf("%d,", msg_test.textures[0].cells[i]);
  // }
  // printf("]\r\n");

  /*FetchSubmapTextures*/
  // carto依存
  auto response_msg = absl::make_unique<::cartographer::io::SubmapTextures>();
  response_msg->version = msg_test.submap_version;
  for (const auto &texture : msg_test.textures)
  {
    const std::string compressed_cells(texture.cells.begin(),
                                       texture.cells.end());
    response_msg->textures.emplace_back(::cartographer::io::SubmapTexture{
        ::cartographer::io::UnpackTextureData(compressed_cells, texture.width, // carto依存
                                              texture.height),
        texture.width, texture.height, texture.resolution,
        ToRigid3d(texture.slice_pose)});
  }

  WriteMetric("submap_query_complete", submap_list_seq, request_id,
              submap_id.trajectory_id, submap_id.submap_index,
              response_msg->textures.size());

  return response_msg;
}

std::unique_ptr<nav_msgs::msg::OccupancyGrid> CreateOccupancyGridMsg(
    const cartographer::io::PaintSubmapSlicesResult &painted_slices,
    const double resolution, const std::string &frame_id,
    const uint32_t &time)
{
  auto occupancy_grid = absl::make_unique<nav_msgs::msg::OccupancyGrid>();
  const int width = cairo_image_surface_get_width(painted_slices.surface.get()); // carto依存
  const int height =
      cairo_image_surface_get_height(painted_slices.surface.get());

  // cairoの処理結果を表示
  printf("cairo_image_surface_get_width: %d height: %d\n", width, height);

  occupancy_grid->nanosec = time;
  occupancy_grid->frame_id = frame_id;
  occupancy_grid->info.map_load_time = time;
  occupancy_grid->info.resolution = resolution;
  occupancy_grid->info.width = width;
  occupancy_grid->info.height = height;
  occupancy_grid->info.origin.position.x =
      -painted_slices.origin.x() * resolution;
  occupancy_grid->info.origin.position.y =
      (-height + painted_slices.origin.y()) * resolution;
  occupancy_grid->info.origin.position.z = 0.;
  occupancy_grid->info.origin.orientation.w = 1.;
  occupancy_grid->info.origin.orientation.x = 0.;
  occupancy_grid->info.origin.orientation.y = 0.;
  occupancy_grid->info.origin.orientation.z = 0.;

  const uint32_t *pixel_data = reinterpret_cast<uint32_t *>(
      cairo_image_surface_get_data(painted_slices.surface.get()));
  occupancy_grid->data.reserve(width * height);
  for (int y = height - 1; y >= 0; --y)
  {
    for (int x = 0; x < width; ++x)
    {
      const uint32_t packed = pixel_data[y * width + x];
      const unsigned char color = packed >> 16;
      const unsigned char observed = packed >> 8;
      const int value =
          observed == 0
              ? -1
              : ::cartographer::common::RoundToInt((1. - color / 255.) * 100.); // carto依存
      CHECK_LE(-1, value);
      CHECK_GE(100, value);
      occupancy_grid->data.push_back(value);
    }
  }

  return occupancy_grid;
}

void DrawAndPublish(mros2::Publisher &map_ready_pub)
{
  // Draw breakdown (2026-12-17): draw_start -> draw_lock_acquired is the wait
  // for mutex_, -> paint_done is PaintSubmapSlices (value: submap count),
  // grid_convert_start -> occupancy_grid_generated is CreateOccupancyGridMsg,
  // and -> map_ready_64b_published is the map_ready publish (2026-12-19).
  WriteMetric("draw_start", g_current_submap_list_seq.load(), 0, -1, -1, 0);
  absl::MutexLock locker(&mutex_); //carto依存
  if (submap_slices_.empty() || last_frame_id_.empty())
  {
    printf("submap_slices_.empty() || last_frame_id_.empty()\n");
    return;
  }
  const uint64_t source_submap_list_seq = g_current_submap_list_seq.load();
  WriteMetric("draw_lock_acquired", source_submap_list_seq, 0, -1, -1, 0);

  // 複数のサブマップを一つのOccupancyGridに描画する
  printf("[DrawAndPublish] PaintSubmapSlices start: submaps=%zu resolution=%lf\n",
         submap_slices_.size(), resolution_);
  auto painted_slices = PaintSubmapSlices(submap_slices_, resolution_); // carto依存
  printf("[DrawAndPublish] PaintSubmapSlices end\n");
  WriteMetric("paint_done", source_submap_list_seq, 0, -1, -1,
              submap_slices_.size());

  WriteMetric("grid_convert_start", source_submap_list_seq, 0, -1, -1, 0);
  printf("[DrawAndPublish] CreateOccupancyGridMsg start\n");
  std::unique_ptr<nav_msgs::msg::OccupancyGrid> msg_ptr =
      CreateOccupancyGridMsg(painted_slices, resolution_, last_frame_id_,
                             last_timestamp_);
  printf("[DrawAndPublish] CreateOccupancyGridMsg end\n");
  WriteMetric("occupancy_grid_generated", source_submap_list_seq, 0, -1, -1,
              msg_ptr->data.size());

  // Notify once the occupancy grid is in memory and before the file write,
  // as in the WACE 2026 cloud build (35ab25a6). The edge build (a17b0c0d),
  // from which b9c40d4 ported this notice, sent it before
  // CreateOccupancyGridMsg, leaving the grid conversion out of the latency.
  if (source_submap_list_seq != 0 &&
      g_last_map_ready_submap_list_seq.load() != source_submap_list_seq)
  {
    std_msgs::msg::String map_ready;
    map_ready.data = MakeMapReadyPayload(g_current_header_sec.load(),
                                         g_current_header_nanosec.load(),
                                         source_submap_list_seq);
    if (map_ready.data.size() == kMapReadyPayloadBytes)
    {
      map_ready_pub.publish(map_ready);
      g_last_map_ready_submap_list_seq.store(source_submap_list_seq);
      WriteMetric("map_ready_64b_published", source_submap_list_seq, 0, -1,
                  -1, map_ready.data.size());
    }
  }

  // for width height data
  printf("*** msg_ptr->data[%d]: [", msg_ptr->data.size());
  // for (int i = 0; i < msg_ptr->data.size(); i++)
  // {
  //   printf("%d,", msg_ptr->data[i]);
  // }
  printf("] ***\n");

  printf("[DrawAndPublish]publishing msg: 'data.size: %d'\r\n", msg_ptr->data.size());
  // msg_ptr->info.width,msg_ptr->info.height,msg_prt->info.resolutionの表示
  printf("[DrawAndPublish]publishing msg: 'info.width: %d height: %d resolution: %lf'\r\n", msg_ptr->info.width, msg_ptr->info.height, msg_ptr->info.resolution);
  //  pub.publish(*msg_ptr);

  // 地図データを /tmp/mROS2-data.txt へ書き出す。
  // 注意: この実行環境では WASI の open()/path_open が、socket とスレッドが動き出した
  // 後だと（fd テーブルロック競合で）ハングする。そこでファイルは main の冒頭で1回だけ
  // open 済み(g_out_fd)。ここでは lseek+ftruncate+write で上書きするだけ（write は健全）。
  if (g_out_fd < 0) {
    return;
  }
  // 先に全内容を1本の文字列に組み立てる（write 回数を最小化）
  printf("[DrawAndPublish] serialize output start\n");
  std::string out;
  out.reserve(msg_ptr->data.size() * 4 + 64);
  out += std::to_string(msg_ptr->info.width);  out += '\n';
  out += std::to_string(msg_ptr->info.height); out += '\n';
  out += std::to_string(msg_ptr->info.resolution); out += '\n';
  out += std::to_string(msg_ptr->info.map_load_time); out += '\n';
  for (size_t i = 0; i < msg_ptr->data.size(); i++) {
    out += std::to_string((int)msg_ptr->data[i]);
    out += ',';
  }
  out += '\n';
  printf("[DrawAndPublish] serialize output end: bytes=%zu\n", out.size());

  printf("[DrawAndPublish] file overwrite start\n");
  lseek(g_out_fd, 0, SEEK_SET);
  ftruncate(g_out_fd, 0);
  size_t off = 0;
  while (off < out.size()) {
    ssize_t n = write(g_out_fd, out.data() + off, out.size() - off);
    if (n <= 0) break;
    off += (size_t)n;
  }
  fsync(g_out_fd);
  printf("[DrawAndPublish] file overwrite end: written=%zu\n", off);
  g_grid_files_written.fetch_add(1);
  WriteMetric("map_file_write_complete", source_submap_list_seq, 0, -1, -1,
              off);
  WriteHealthSnapshot("grid_file_written");
}

int main(int argc, char *argv[])
{
  // socket/スレッドが動き出す前に出力ファイルを開く（この時点なら path_open は安全）。
  // 以後 DrawAndPublish は write で上書きするだけ。
  g_out_fd = open("/tmp/mROS2-data.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (g_out_fd < 0) {
    fprintf(stderr, "[occupancy_grid_node] cannot open /tmp/mROS2-data.txt"
            " (errno=%d) -- iwasm を --dir=/tmp 付きで起動しているか確認\n", errno);
  }
  g_health_fd = open("/tmp/occupancy_grid_node_health.txt",
                     O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (g_health_fd < 0) {
    fprintf(stderr, "[occupancy_grid_node] cannot open health file (errno=%d)\n",
            errno);
  } else {
    WriteHealthSnapshot("boot");
  }
  g_metrics_fd = open("/tmp/occupancy_grid_node_metrics.csv",
                      O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (g_metrics_fd < 0) {
    fprintf(stderr, "[occupancy_grid_node] cannot open metrics file (errno=%d)\n",
            errno);
  } else {
    static const char kMetricsHeader[] =
        "tick_ms,event,submap_list_seq,request_id,trajectory_id,submap_index,value\n";
    write(g_metrics_fd, kMetricsHeader, sizeof(kMetricsHeader) - 1);
  }

  netif_wasm_add(NETIF_IPADDR, NETIF_NETMASK);

  osKernelStart();

  printf("mros2-posix start!\r\n");
  printf("app name: occupancy_grid_node\r\n");
  mros2::init(0, NULL);
  MROS2_DEBUG("mROS 2 initialization is completed\r\n");

  mros2::Node node = mros2::Node::create_node("mros2_node");
  mros2::Publisher pub = node.create_publisher<nav_msgs::msg::OccupancyGrid>("map", 10);
  // Best Effort: the current mROS 2 publishes Best Effort only, and the relay
  // subscribes to this 64-byte completion notice with Best Effort too.
  mros2::Publisher map_ready_pub =
      node.create_publisher<std_msgs::msg::String>("map_ready_64b", 10);
  mros2::Publisher client = node.create_client<service_msgs::msg::SubmapQuery_client>("submap_query", 10);
  // mros2::Publisher pub = node.create_publisher<std_msgs::msg::Int64>("add_two_ints", 10);

  osDelay(100);
  MROS2_INFO("ready to pub/sub message\r\n");
  const auto service_timeout = std::chrono::seconds(2);

  handleSubmapList =
      [&client, service_timeout](  // submap_slices_ is global; not captured
          cartographer_ros_msgs::msg::SubmapList *msg)
      -> void
  {
    const uint64_t submap_list_seq = g_submap_list_callbacks.fetch_add(1) + 1;
    WriteMetric("submap_list_received", submap_list_seq, 0, -1, -1,
                msg->submap.size());
    WriteHealthSnapshot("submap_list_deserialized");
    // osDelay(10);
    absl::MutexLock locker(&mutex_);

    // We do not do any work if nobody listens.
    // if (this->count_publishers(kSubmapListTopic) == 0) {
    //   return;
    // }

    printf("subscribed msg cartographer_ros_msgs::msg::SubmapList\n");
    printf("subscribed msg: 'sec: %d'\r\n", msg->sec);
    printf("subscribed msg: 'nanosec: %d'\r\n", msg->nanosec);
    printf("subscribed msg: 'frame_id: %s'\r\n", msg->frame_id.c_str());
    printf("submap size: %d\n", msg->submap.size());
    if (msg->submap.size() == 0)
    {
      return;
    }
    printf("service publishing msg: [msg->submap[roop_count]] trajectory_id: '%d' + submap_index: '%d'\r\n", msg->submap[0].trajectory_id, msg->submap[0].submap_index);
    printf("submap version: %d\n", msg->submap[0].submap_version);

    // Keep track of submap IDs that don't appear in the message anymore.
    std::set<SubmapId> submap_ids_to_delete;
    for (const auto &pair : submap_slices_)
    {
      submap_ids_to_delete.insert(pair.first);
    }

    // auto response = client.async_send_request(msg);
    int roop_count = 0;
    for (const auto &submap_msg : msg->submap)
    {
      printf("submap[%d]:\n", roop_count);
      const SubmapId id{submap_msg.trajectory_id, submap_msg.submap_index};
      submap_ids_to_delete.erase(id);
      // if ((submap_msg.is_frozen && !FLAGS_include_frozen_submaps) ||
      //     (!submap_msg.is_frozen && !FLAGS_include_unfrozen_submaps))
      // {
      //   continue;
      // }
      // carto依存
      SubmapSlice &submap_slice = submap_slices_[id];
      // carto依存
      submap_slice.pose = ToRigid3d(submap_msg.pose);
      submap_slice.metadata_version = submap_msg.submap_version;

      // SubmapListは状態通知として繰り返し来る。poseは上で毎回更新済み
      // なので、texture queryは未取得または前回取得したtextureより新しい
      // versionに限る。順序が入れ替わった古い通知もここで無視する。
      const auto fetched_version = fetched_submap_versions_.find(id);
      const bool needs_texture =
          submap_slice.surface == nullptr ||
          fetched_version == fetched_submap_versions_.end() ||
          submap_msg.submap_version > fetched_version->second;
      if (!needs_texture)
      {
        ++roop_count;
        continue;
      }

      // 移動中はversionが連続して更新され得るため、サービス要求はsubmap
      // ごとに最大1 Hzとする。次のSubmapListで最新versionをまとめて取得する。
      const auto now = std::chrono::steady_clock::now();
      const auto last_query = last_submap_query_times_.find(id);
      if (last_query != last_submap_query_times_.end() &&
          now - last_query->second < kSubmapQueryMinInterval)
      {
        ++roop_count;
        continue;
      }
      last_submap_query_times_[id] = now;

      /*FetchSubmapTextures*/
      auto fetched_textures = FetchSubmapTextures(
          id, client,
          service_timeout, submap_list_seq);

      if (fetched_textures == nullptr)
      {
        printf("----- fetched_textures == nullptr; retry on a later SubmapList -----\n");
        ++roop_count;
        continue;
      }
      // CHECK(!fetched_textures->textures.empty());
      // fetched_textures->versionをprint
      printf("fetched_textures->version: %d\n", fetched_textures->version);
      submap_slice.version = fetched_textures->version;
      fetched_submap_versions_[id] = fetched_textures->version;

      const auto fetched_texture = fetched_textures->textures.begin();
      submap_slice.width = fetched_texture->width;
      submap_slice.height = fetched_texture->height;
      submap_slice.slice_pose = fetched_texture->slice_pose;
      submap_slice.resolution = fetched_texture->resolution;
      submap_slice.cairo_data.clear();
      // textureを画像に変換する
      submap_slice.surface = ::cartographer::io::DrawTexture( // carto依存
          fetched_texture->pixels.intensity, fetched_texture->pixels.alpha,
          fetched_texture->width, fetched_texture->height,
          &submap_slice.cairo_data);
      g_textures_applied.fetch_add(1);
      WriteHealthSnapshot("texture_applied");

      // submap_slice_test.resolution
      printf("[Testing]submap_slice.resolution: %lf\n", submap_slice.resolution);
      // submap_sline_test.width, submap_sline_test.height
      printf("[Testing]submap_slice.width: %d height: %d\n", submap_slice.width, submap_slice.height);

      /*データが入ってるかテスト*/
      const SubmapId id_test{0, 0};
      SubmapSlice &submap_slice_test = submap_slices_[id_test];
      // submap_slice_test.resolution
      printf("[Testing]submap_slice_test.resolution: %lf\n", submap_slice_test.resolution);
      // submap_sline_test.width, submap_sline_test.height
      printf("[Testing]submap_slice_test.width: %d height: %d\n", submap_slice_test.width, submap_slice_test.height);

      roop_count++;
    } // msg->submap分のループ

    // Delete all submaps that didn't appear in the message.
    for (const auto &id : submap_ids_to_delete)
    {
      submap_slices_.erase(id);
      fetched_submap_versions_.erase(id);
      last_submap_query_times_.erase(id);
    }
    last_timestamp_ = msg->nanosec; // msg->header.stamp;
    last_frame_id_ = msg->frame_id; // msg->header.frame_id;
    g_current_submap_list_seq.store(submap_list_seq);
    g_current_header_sec.store(msg->sec);
    g_current_header_nanosec.store(msg->nanosec);
    WriteMetric("submap_list_applied", submap_list_seq, 0, -1, -1,
                submap_slices_.size());
  };

  mros2::wait_service(1); // ertps内で照合をmrosgawani
  mros2::Subscriber sub = node.create_subscription<cartographer_ros_msgs::msg::SubmapList>("submap_list", 10, handleSubmapListWrapper);

  // osDelay(10000);

  /*データが入ってるかテスト*/
  const SubmapId id_test{0, 0};
  SubmapSlice &submap_slice_test = submap_slices_[id_test];
  // submap_slice_test.resolution
  printf("[Testing-mainfunc]submap_slice_test.resolution: %lf\n", submap_slice_test.resolution);
  // submap_sline_test.width, submap_sline_test.height
  printf("[Testing-mainfunc]submap_slice_test.width: %d height: %d\n", submap_slice_test.width, submap_slice_test.height);

  for (int i = 0; i < 2000; i++)
  {
    printf("roop_count: %d\n", i);
    DrawAndPublish(map_ready_pub);
    osDelay(1000);
  }

  mros2::spin();
  return 0;
}
