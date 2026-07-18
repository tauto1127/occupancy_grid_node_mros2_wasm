
#include "service_msgs/msg/SubmapQuery_client.hpp"  // for explicit instantiation below
// // #include "std_msgs/msg/string.hpp"
// #include "std_msgs/msg/int64.hpp"

// // template mros2::Publisher mros2::Node::create_publisher<std_msgs::msg::String>(std::string topic_name, int qos);
// template mros2::Publisher mros2::Node::create_service_publisher<std_msgs::msg::String>(std::string topic_name, int qos);
// // template void mros2::Publisher::publish(std_msgs::msg::String &msg);
// // template mros2::Subscriber mros2::Node::create_service_subscription<std_msgs::msg::String>(std::string topic_name, int qos, void (*fp)(std_msgs::msg::String *));
// template mros2::Subscriber mros2::Node::create_service_subscription<std_msgs::msg::Int64>(std::string topic_name, int qos, void (*fp)(std_msgs::msg::Int64 *));
// // template mros2::Subscriber mros2::Node::create_subscription(std::string topic_name, int qos, void (*fp)(std_msgs::msg::String *));
// // template void mros2::Subscriber::callback_handler<std_msgs::msg::String>(void *callee, const rtps::ReaderCacheChange &cacheChange);

// #include "/home/oss-wasm/Documents/test-mros/vm_share/mros2-posix/workspace/custom_msgs/service_msgs/msg/SubmapQuery_client.hpp"
// template mros2::Publisher mros2::Node::create_client_publisher<service_msgs::msg::SubmapQuery_client>(std::string topic_name, int qos, std::string type_name);
// // template void mros2::Publisher::publish(std_msgs::msg::String &msg);
// template mros2::Subscriber mros2::Node::create_client_subscription<std_msgs::msg::Int64>(std::string topic_name, int qos, void (*fp)(std_msgs::msg::Int64 *), std::string type_name);
// template mros2::Subscriber mros2::Node::create_subscription(std::string topic_name, int qos, void (*fp)(std_msgs::msg::String *));
// template void mros2::Subscriber::callback_handler<std_msgs::msg::String>(void *callee, const rtps::ReaderCacheChange &cacheChange);
template mros2::Publisher mros2::Node::create_client<service_msgs::msg::SubmapQuery_client>(std::string topic_name, int qos);
template std::future<std::vector<uint8_t>> mros2::Publisher::async_send_request(service_msgs::msg::SubmapQuery_client &msg, uint32_t *request_id);
