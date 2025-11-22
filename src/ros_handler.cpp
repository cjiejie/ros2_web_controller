#include "ros_handler.h"
#include <rclcpp/rclcpp.hpp>
#include <geometry_msgs/msg/twist.hpp>
#include <std_msgs/msg/float32.hpp>
#include <std_msgs/msg/float64.hpp>
#include <std_msgs/msg/float64_multi_array.hpp>
#include <std_msgs/msg/int32.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_srvs/srv/empty.hpp>
#include <chrono>
#include <thread>
#include <sstream>
#include <regex>
#include <limits>
#include <cstdlib>  // 添加system函数支持
#include <cstdio>    // 添加popen函数支持
#include <memory>   // 添加unique_ptr支持

namespace ros_web_controller {

RosHandler::RosHandler(std::shared_ptr<rclcpp::Node> node)
    : node_(node)
    , locomotion_cmd_pub_(nullptr)
    , current_locomotion_cmd_{0.0, 0.0, 0.0}  // 初始化vx, vy, vw为0
    , topic_update_timer_(nullptr) {
}

RosHandler::~RosHandler() {
    // 停止话题更新定时器
    if (topic_update_timer_) {
        topic_update_timer_->cancel();
        topic_update_timer_.reset();
    }
    
    // 清理所有订阅器
    {
        std::lock_guard<std::mutex> lock(topics_mutex_);
        subscribers_.clear();
        callbacks_.clear();
        available_topics_.clear();
        topic_types_.clear();
    }
    
    RCLCPP_INFO(node_->get_logger(), "ROS处理器析构完成");
}

bool RosHandler::initialize() {
    if (locomotion_cmd_pub_ && topic_update_timer_) {
        RCLCPP_WARN(node_->get_logger(), "ROS处理器已经初始化");
        return true;
    }
    
    if (!node_) {
        RCLCPP_ERROR(rclcpp::get_logger("ros_handler"), "ROS节点无效");
        return false;
    }
    
    try {
        // 获取参数值（如果参数已通过overrides声明，则使用声明的值，否则使用默认值）
        std::string locomotion_cmd_topic = node_->get_parameter_or("locomotion_cmd_topic", std::string("/locomotion_command"));
        double update_interval = node_->get_parameter_or("topics_update_interval", 2.0);
        
        // 创建运动命令发布器
        locomotion_cmd_pub_ = node_->create_publisher<std_msgs::msg::Float64MultiArray>(
            locomotion_cmd_topic, rclcpp::QoS(10));
        
        // 创建话题更新定时器
        topic_update_timer_ = node_->create_wall_timer(
            std::chrono::duration<double>(update_interval),
            std::bind(&RosHandler::topicUpdateTimerCallback, this));
        
        RCLCPP_INFO(node_->get_logger(), "ROS处理器初始化完成");
        RCLCPP_INFO(node_->get_logger(), "  运动命令话题: %s", locomotion_cmd_topic.c_str());
        RCLCPP_INFO(node_->get_logger(), "  话题更新间隔: %.1f秒", update_interval);
        
        return true;
        
    } catch (const std::exception& e) {
        RCLCPP_ERROR(node_->get_logger(), "ROS处理器初始化失败: %s", e.what());
        return false;
    }
}

void RosHandler::publishVelocity(double vx, double vy, double vw) {
    if (!locomotion_cmd_pub_) {
        RCLCPP_WARN(node_->get_logger(), "运动命令发布器未初始化");
        return;
    }
    
    auto locomotion_msg = std::make_unique<std_msgs::msg::Float64MultiArray>();
    
    // 设置数据布局
    locomotion_msg->layout.dim.resize(1);
    locomotion_msg->layout.dim[0].label = "velocity";
    locomotion_msg->layout.dim[0].size = 3;
    locomotion_msg->layout.dim[0].stride = 3;
    
    // 设置数据
    locomotion_msg->data.resize(3);
    locomotion_msg->data[0] = vx;  // x方向速度
    locomotion_msg->data[1] = vy;  // y方向速度
    locomotion_msg->data[2] = vw;  // 角速度
    
    locomotion_cmd_pub_->publish(std::move(locomotion_msg));
    
    // 更新当前命令
    {
        std::lock_guard<std::mutex> lock(locomotion_cmd_mutex_);
        current_locomotion_cmd_[0] = vx;
        current_locomotion_cmd_[1] = vy;
        current_locomotion_cmd_[2] = vw;
    }
    
    RCLCPP_DEBUG(node_->get_logger(), "发布运动命令: vx=%.2f, vy=%.2f, vw=%.2f", vx, vy, vw);
}

std::vector<std::string> RosHandler::getAvailableTopics() const {
    std::lock_guard<std::mutex> lock(topics_mutex_);
    return available_topics_;
}

bool RosHandler::subscribeTopic(const std::string& topic_name, TopicDataCallback callback) {
    std::lock_guard<std::mutex> lock(topics_mutex_);
    
    // 检查是否已经订阅
    if (subscribers_.find(topic_name) != subscribers_.end()) {
        RCLCPP_WARN(node_->get_logger(), "话题 %s 已经订阅", topic_name.c_str());
        return true;
    }
    
    // 获取话题类型 - 在ROS2中需要动态获取话题类型
    std::string topic_type;
    auto it = topic_types_.find(topic_name);
    if (it != topic_types_.end()) {
        topic_type = it->second;
    } else {
        RCLCPP_ERROR(node_->get_logger(), "无法获取话题 %s 的类型", topic_name.c_str());
        return false;
    }
    
    try {
        // 根据话题类型创建订阅器
        rclcpp::SubscriptionBase::SharedPtr sub;
        
        if (topic_type == "std_msgs/msg/Float32") {
            auto subscription = node_->create_subscription<std_msgs::msg::Float32>(
                topic_name, 10,
                [this, topic_name](const std_msgs::msg::Float32::SharedPtr msg) {
                    this->topicCallback<std_msgs::msg::Float32>(topic_name, msg);
                });
            sub = subscription;
        } else if (topic_type == "std_msgs/msg/Float64") {
            auto subscription = node_->create_subscription<std_msgs::msg::Float64>(
                topic_name, 10,
                [this, topic_name](const std_msgs::msg::Float64::SharedPtr msg) {
                    this->topicCallback<std_msgs::msg::Float64>(topic_name, msg);
                });
            sub = subscription;
        } else if (topic_type == "std_msgs/msg/Int32") {
            auto subscription = node_->create_subscription<std_msgs::msg::Int32>(
                topic_name, 10,
                [this, topic_name](const std_msgs::msg::Int32::SharedPtr msg) {
                    this->topicCallback<std_msgs::msg::Int32>(topic_name, msg);
                });
            sub = subscription;
        } else {
            RCLCPP_ERROR(node_->get_logger(), "不支持的话题类型: %s", topic_type.c_str());
            return false;
        }
        
        if (sub) {
            subscribers_[topic_name] = sub;
            callbacks_[topic_name] = callback;
            RCLCPP_INFO(node_->get_logger(), "成功订阅话题: %s [%s]", topic_name.c_str(), topic_type.c_str());
            return true;
        } else {
            RCLCPP_ERROR(node_->get_logger(), "订阅话题 %s 失败", topic_name.c_str());
            return false;
        }
        
    } catch (const std::exception& e) {
        RCLCPP_ERROR(node_->get_logger(), "订阅话题 %s 时发生异常: %s", topic_name.c_str(), e.what());
        return false;
    }
}

void RosHandler::unsubscribeTopic(const std::string& topic_name) {
    std::lock_guard<std::mutex> lock(topics_mutex_);
    
    auto it = subscribers_.find(topic_name);
    if (it != subscribers_.end()) {
        it->second.reset(); // 释放订阅器
        subscribers_.erase(it);
        callbacks_.erase(topic_name);
        RCLCPP_INFO(node_->get_logger(), "取消订阅话题: %s", topic_name.c_str());
    }
}

std::string RosHandler::executeCommand(const std::string& command) {
    RCLCPP_INFO(node_->get_logger(), "执行ROS命令: %s", command.c_str());
    
    // 检查命令是否包含source命令，如果是则使用bash执行
    std::string full_command;
    if (command.find("source") != std::string::npos) {
        // 使用bash -c执行包含source的命令
        full_command = "bash -c \"" + command + "\"";
        RCLCPP_DEBUG(node_->get_logger(), "检测到source命令，使用bash执行: %s", full_command.c_str());
    } else {
        // 直接执行其他命令
        full_command = command;
    }
    
    // 使用popen执行命令并获取输出
    std::string result;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(full_command.c_str(), "r"), pclose);
    
    if (!pipe) {
        RCLCPP_ERROR(node_->get_logger(), "执行命令失败: %s", full_command.c_str());
        return "命令执行失败: 无法创建进程";
    }
    
    char buffer[128];
    while (fgets(buffer, sizeof(buffer), pipe.get()) != nullptr) {
        result += buffer;
    }
    
    // 检查命令执行状态
    int status = pclose(pipe.release());
    if (status != 0) {
        RCLCPP_ERROR(node_->get_logger(), "命令执行失败，退出码: %d", status);
        return "命令执行失败，退出码: " + std::to_string(status) + "\n输出: " + result;
    }
    
    RCLCPP_INFO(node_->get_logger(), "命令执行成功: %s", full_command.c_str());
    return "命令执行成功\n输出: " + result;
}

void RosHandler::getCurrentVelocity(double& vx, double& vy, double& vw) const {
    std::lock_guard<std::mutex> lock(locomotion_cmd_mutex_);
    vx = current_locomotion_cmd_[0];
    vy = current_locomotion_cmd_[1];
    vw = current_locomotion_cmd_[2];
}

template<typename T>
void RosHandler::topicCallback(const std::string& topic_name, const typename T::SharedPtr msg) {
    double value = extractNumericData<T>(msg);
    if (!std::isnan(value)) {
        auto now = node_->now();
        double timestamp = now.seconds();
        
        // 调用注册的回调函数
        std::lock_guard<std::mutex> lock(topics_mutex_);
        auto it = callbacks_.find(topic_name);
        if (it != callbacks_.end() && it->second) {
            it->second(topic_name, value, timestamp);
        }
    }
}

template<typename T>
double RosHandler::extractNumericData(const typename T::SharedPtr msg) const {
    try {
        if constexpr (std::is_same_v<T, std_msgs::msg::Float32>) {
            return msg ? msg->data : std::numeric_limits<double>::quiet_NaN();
        } else if constexpr (std::is_same_v<T, std_msgs::msg::Float64>) {
            return msg ? msg->data : std::numeric_limits<double>::quiet_NaN();
        } else if constexpr (std::is_same_v<T, std_msgs::msg::Int32>) {
            return msg ? static_cast<double>(msg->data) : std::numeric_limits<double>::quiet_NaN();
        } else {
            return std::numeric_limits<double>::quiet_NaN();
        }
    } catch (const std::exception& e) {
        RCLCPP_ERROR(node_->get_logger(), "提取数值数据失败: %s", e.what());
        return std::numeric_limits<double>::quiet_NaN();
    }
}

void RosHandler::updateTopicInfo() {
    std::lock_guard<std::mutex> lock(topics_mutex_);
    available_topics_.clear();
    topic_types_.clear();
    
    // 添加默认话题
    available_topics_.push_back("/locomotion_command");
    topic_types_["/locomotion_command"] = "std_msgs/msg/Float64MultiArray";
    
    // 这里可以添加更多话题
    // available_topics_.push_back("/other_topic");
    // topic_types_["/other_topic"] = "std_msgs/msg/Float64";
}

void RosHandler::topicUpdateTimerCallback() {
    updateTopicInfo();
}

// 显式实例化模板函数
template void RosHandler::topicCallback<std_msgs::msg::Float32>(const std::string&, const std_msgs::msg::Float32::SharedPtr);
template void RosHandler::topicCallback<std_msgs::msg::Float64>(const std::string&, const std_msgs::msg::Float64::SharedPtr);
template void RosHandler::topicCallback<std_msgs::msg::Int32>(const std::string&, const std_msgs::msg::Int32::SharedPtr);

template double RosHandler::extractNumericData<std_msgs::msg::Float32>(const std_msgs::msg::Float32::SharedPtr) const;
template double RosHandler::extractNumericData<std_msgs::msg::Float64>(const std_msgs::msg::Float64::SharedPtr) const;
template double RosHandler::extractNumericData<std_msgs::msg::Int32>(const std_msgs::msg::Int32::SharedPtr) const;

} // namespace ros_web_controller