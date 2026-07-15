// WASM shim for cartographer/mapping/id.h
//
// The real header pulls proto/pose_graph.pb.h (protobuf), glog/logging.h and
// common/time.h plus a large family of id/range/grid helper types. The
// occupancy_grid_node only uses SubmapId (as a std::map key), so we provide
// just that, with the same fields and ordering. ToProto() is dropped (protobuf).
#ifndef CARTOGRAPHER_MAPPING_ID_H_
#define CARTOGRAPHER_MAPPING_ID_H_

#include <ostream>
#include <tuple>

namespace cartographer {
namespace mapping {

// Uniquely identifies a submap using a combination of a unique trajectory ID
// and a zero-based index of the submap inside that trajectory.
struct SubmapId {
  SubmapId(int trajectory_id, int submap_index)
      : trajectory_id(trajectory_id), submap_index(submap_index) {}

  int trajectory_id;
  int submap_index;

  bool operator==(const SubmapId& other) const {
    return std::forward_as_tuple(trajectory_id, submap_index) ==
           std::forward_as_tuple(other.trajectory_id, other.submap_index);
  }
  bool operator!=(const SubmapId& other) const { return !operator==(other); }
  bool operator<(const SubmapId& other) const {
    return std::forward_as_tuple(trajectory_id, submap_index) <
           std::forward_as_tuple(other.trajectory_id, other.submap_index);
  }
};

inline std::ostream& operator<<(std::ostream& os, const SubmapId& v) {
  return os << "(" << v.trajectory_id << ", " << v.submap_index << ")";
}

}  // namespace mapping
}  // namespace cartographer

#endif  // CARTOGRAPHER_MAPPING_ID_H_
