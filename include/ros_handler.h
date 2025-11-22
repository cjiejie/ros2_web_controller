#ifndef ROS_WEB_CONTROLLER_ROS_HANDLER_H
#define ROS_WEB_CONTROLLER_ROS_HANDLER_H

#include <rclcpp/rclcpp.hpp>
#include <geometry_msgs/msg/twist.hpp>
#include <std_msgs/msg/float32.hpp>
#include <std_msgs/msg/float64.hpp>
#include <std_msgs/msg/float64_multi_array.hpp>
#include <std_msgs/msg/int32.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_srvs/srv/empty.hpp>
#include <rcl_interfaces/msg/parameter.hpp>
#include <map>
#include <string>
#include <vector>
#include <mutex>
#include <functional>
#include <memory>

namespace ros_web_controller {

// ROS2消息类型别名
using Twist = geometry_msgs::msg::Twist;
using Float32 = std_msgs::msg::Float32;
using Float64 = std_msgs::msg::Float64;
using Float64MultiArray = std_msgs::msg::Float64MultiArray;
using Int32 = std_msgs::msg::Int32;
using String = std_msgs::msg::String;
using EmptySrv = std_srvs::srv::Empty;

/**
 * @brief 话题数据回调函数类型
 */
using TopicDataCallback = std::function<void(const std::string&, double, double)>;

/**
 * @brief ROS2处理器类
 * 处理所有ROS相关的操作，包括话题发布/订阅、服务调用等
 */
class RosHandler {
public:
    /**
     * @brief 构造函数
     * @param node ROS2节点共享指针
     */
    explicit RosHandler(std::shared_ptr<rclcpp::Node> node);
    
    /**
     * @brief 析构函数
     */
    ~RosHandler();
    
    /**
     * @brief 初始化处理器
     * @return 初始化成功返回true
     */
    bool initialize();
    
    /**
     * @brief 发布速度控制命令
     * @param vx x方向速度
     * @param vy y方向速度
     * @param vw 角速度
     */
    void publishVelocity(double vx, double vy, double vw);
    
    /**
     * @brief 获取可用话题列表
     * @return 话题名称列表
     */
    std::vector<std::string> getAvailableTopics() const;
    
    /**
     * @brief 订阅指定话题
     * @param topic_name 话题名称
     * @param callback 数据回调函数
     * @return 订阅成功返回true
     */
    bool subscribeTopic(const std::string& topic_name, TopicDataCallback callback);
    
    /**
     * @brief 取消订阅指定话题
     * @param topic_name 话题名称
     */
    void unsubscribeTopic(const std::string& topic_name);
    
    /**
     * @brief 执行ROS命令
     * @param command 命令字符串
     * @return 执行结果
     */
    std::string executeCommand(const std::string& command);
    
    /**
     * @brief 获取当前速度命令
     * @param vx 输出x方向速度
     * @param vy 输出y方向速度
     * @param vw 输出角速度
     */
    void getCurrentVelocity(double& vx, double& vy, double& vw) const;
    
private:
    /**
     * @brief 通用话题回调函数模板
     * @tparam T 消息类型
     * @param topic_name 话题名称
     * @param msg 消息共享指针
     */
    template<typename T>
    void topicCallback(const std::string& topic_name, const typename T::SharedPtr msg);
    
    /**
     * @brief 提取数值数据
     * @param msg 消息共享指针
     * @return 提取的数值，失败返回NaN
     */
    template<typename T>
    double extractNumericData(const typename T::SharedPtr msg) const;
    
    /**
     * @brief 更新话题信息
     */
    void updateTopicInfo();
    
    /**
     * @brief 话题信息更新定时器回调
     */
    void topicUpdateTimerCallback();
    
private:
    std::shared_ptr<rclcpp::Node> node_;      // ROS2节点共享指针
    
    rclcpp::Publisher<Float64MultiArray>::SharedPtr locomotion_cmd_pub_;  // 运动命令发布器
    std::vector<double> current_locomotion_cmd_;                          // 当前运动命令 [vx, vy, vw]
    mutable std::mutex locomotion_cmd_mutex_;                               // 运动命令互斥锁
    
    // 话题订阅相关
    std::map<std::string, rclcpp::SubscriptionBase::SharedPtr> subscribers_; // 话题订阅器映射
    std::map<std::string, TopicDataCallback> callbacks_; // 话题回调函数映射
    std::map<std::string, std::string> topic_types_;     // 话题类型映射
    mutable std::mutex topics_mutex_;                    // 话题相关互斥锁
    
    // 可用话题列表
    std::vector<std::string> available_topics_;
    rclcpp::TimerBase::SharedPtr topic_update_timer_;      // 话题更新定时器
    
    // 配置参数
    std::string locomotion_cmd_topic_;          // 运动命令话题名称
    double max_linear_vel_;                      // 最大线速度
    double max_angular_vel_;                     // 最大角速度
};

} // namespace ros_web_controller

#endif // ROS_WEB_CONTROLLER_ROS_HANDLER_H