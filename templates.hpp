
#include "cartographer_ros_msgs/msg/submap_list.hpp"
#include "std_msgs/msg/string.hpp"
#include "nav_msgs/msg/occupancy_grid.hpp"
#include "std_msgs/msg/int64.hpp"


template mros2::Publisher mros2::Node::create_publisher<nav_msgs::msg::OccupancyGrid>(std::string topic_name, int qos, bool reliable);
template mros2::Publisher mros2::Node::create_publisher<nav_msgs::msg::OccupancyGrid>(std::string topic_name, int qos);
template void mros2::Publisher::publish(nav_msgs::msg::OccupancyGrid &msg);

template mros2::Publisher mros2::Node::create_publisher<std_msgs::msg::String>(std::string topic_name, int qos, bool reliable);
template mros2::Publisher mros2::Node::create_publisher<std_msgs::msg::String>(std::string topic_name, int qos);
template void mros2::Publisher::publish(std_msgs::msg::String &msg);

template mros2::Publisher mros2::Node::create_publisher<std_msgs::msg::Int64>(std::string topic_name, int qos, bool reliable);
template mros2::Publisher mros2::Node::create_publisher<std_msgs::msg::Int64>(std::string topic_name, int qos);
template void mros2::Publisher::publish(std_msgs::msg::Int64 &msg);



template mros2::Subscriber mros2::Node::create_subscription(std::string topic_name, int qos, void (*fp)(cartographer_ros_msgs::msg::SubmapList*), bool reliable);
template mros2::Subscriber mros2::Node::create_subscription(std::string topic_name, int qos, void (*fp)(cartographer_ros_msgs::msg::SubmapList*));
template void mros2::Subscriber::callback_handler<cartographer_ros_msgs::msg::SubmapList>(void *callee, const rtps::ReaderCacheChange &cacheChange);
