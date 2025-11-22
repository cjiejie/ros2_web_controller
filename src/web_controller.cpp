#include "web_controller.h"
#include "ros_handler.h"
#include "web_server.h"
#include "command_manager.h"
#include <rclcpp/rclcpp.hpp>
#include <thread>
#include <chrono>
#include <ament_index_cpp/get_package_share_directory.hpp>

namespace ros_web_controller {

WebController::WebController(const rclcpp::NodeOptions& options)
    : Node("ros_web_controller", options)
    , web_server_(nullptr)
    , ros_handler_(nullptr)
    , cmd_manager_(nullptr)
    , running_(false) {
}

WebController::~WebController() {
    // 确保在析构时停止所有组件
    stop();
    
    RCLCPP_INFO(this->get_logger(), "Web控制器析构完成");
}

bool WebController::initialize() {
    try {
        // 获取参数值（如果参数已通过overrides声明，则使用声明的值，否则使用默认值）
        int web_port = this->get_parameter_or("web_port", 8527);
        std::string web_root = this->get_parameter_or("web_root", std::string("./web"));
        std::string config_file = this->get_parameter_or("config_file", 
            ament_index_cpp::get_package_share_directory("ros_web_controller") + "/config/preset_commands.yaml");
        int ros_spin_rate = this->get_parameter_or("ros_spin_rate", 10);
        
        // 创建ROS处理器
        ros_handler_ = std::make_unique<RosHandler>(this->shared_from_this());
        if (!ros_handler_->initialize()) {
            RCLCPP_ERROR(this->get_logger(), "ROS处理器初始化失败");
            return false;
        }
        
        // 创建命令管理器
        cmd_manager_ = std::make_unique<CommandManager>(config_file);
        if (!cmd_manager_->initialize()) {
            RCLCPP_ERROR(this->get_logger(), "命令管理器初始化失败");
            return false;
        }
        
        // 创建Web服务器
        web_server_ = std::make_unique<WebServer>(web_port, web_root);
        if (!web_server_->initialize(ros_handler_.get(), cmd_manager_.get())) {
            RCLCPP_ERROR(this->get_logger(), "Web服务器初始化失败");
            return false;
        }
        
        // 设置ROS旋转频率
        ros_spin_rate_ = ros_spin_rate;
        
        RCLCPP_INFO(this->get_logger(), "Web控制器初始化完成");
        RCLCPP_INFO(this->get_logger(), "  Web端口: %d", web_port);
        RCLCPP_INFO(this->get_logger(), "  Web根目录: %s", web_root.c_str());
        RCLCPP_INFO(this->get_logger(), "  ROS旋转频率: %d Hz", ros_spin_rate);
        
        return true;
        
    } catch (const std::exception& e) {
        RCLCPP_ERROR(this->get_logger(), "Web控制器初始化失败: %s", e.what());
        return false;
    }
}

void WebController::start() {
    if (running_) {
        RCLCPP_WARN(this->get_logger(), "Web控制器已经在运行中");
        return;
    }
    
    if (!web_server_->start()) {
        RCLCPP_ERROR(this->get_logger(), "启动Web服务器失败");
        return;
    }
    
    running_ = true;
    ros_spin_thread_ = std::thread(&WebController::rosSpinLoop, this);
    
    RCLCPP_INFO(this->get_logger(), "Web控制器启动完成");
}

void WebController::stop() {
    if (!running_) {
        return;
    }
    
    running_ = false;
    
    // 停止Web服务器
    if (web_server_) {
        web_server_->stop();
    }
    
    // 等待ROS旋转线程结束
    if (ros_spin_thread_.joinable()) {
        ros_spin_thread_.join();
    }
    
    RCLCPP_INFO(this->get_logger(), "Web控制器已停止");
}

void WebController::rosSpinLoop() {
    RCLCPP_INFO(this->get_logger(), "Web控制器ROS旋转循环启动");
    
    while (rclcpp::ok() && running_) {
        // 处理ROS回调
        rclcpp::spin_some(this->shared_from_this());
        
        // 控制频率
        std::this_thread::sleep_for(std::chrono::milliseconds(1000 / ros_spin_rate_));
    }
    
    RCLCPP_INFO(this->get_logger(), "Web控制器ROS旋转循环结束");
}

} // namespace ros_web_controller