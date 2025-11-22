#include <rclcpp/rclcpp.hpp>
#include <signal.h>
#include <memory>
#include "web_controller.h"

// 全局控制器指针，用于信号处理
std::shared_ptr<ros_web_controller::WebController> g_controller = nullptr;

/**
 * @brief 信号处理函数
 * @param sig 信号编号
 */
void signalHandler(int sig) {
    if (g_controller) {
        RCLCPP_INFO(g_controller->get_logger(), "接收到信号 %d，正在关闭控制器...", sig);
        g_controller->stop();
    }
    rclcpp::shutdown();
}

/**
 * @brief 主函数
 * @param argc 参数数量
 * @param argv 参数数组
 * @return 退出码
 */
int main(int argc, char** argv) {
    // 初始化ROS2
    rclcpp::init(argc, argv);
    
    // 设置信号处理
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    try {
        // 创建Web控制器节点
        rclcpp::NodeOptions options;
        options.allow_undeclared_parameters(true);
        options.automatically_declare_parameters_from_overrides(true);
        
        g_controller = std::make_shared<ros_web_controller::WebController>(options);
        
        // 初始化控制器
        if (!g_controller->initialize()) {
            RCLCPP_ERROR(g_controller->get_logger(), "Web控制器初始化失败");
            return 1;
        }
        
        // 启动控制器
        g_controller->start();
        
        RCLCPP_INFO(g_controller->get_logger(), "ROS2 Web控制器启动成功");
        RCLCPP_INFO(g_controller->get_logger(), "请在浏览器中访问 http://localhost:8527 进行控制");
        
        // 等待控制器停止（不再使用多线程执行器）
        while (g_controller->isRunning() && rclcpp::ok()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
    } catch (const std::exception& e) {
        RCLCPP_ERROR(rclcpp::get_logger("main"), "异常发生: %s", e.what());
        return 1;
    }
    
    RCLCPP_INFO(rclcpp::get_logger("main"), "ROS2 Web控制器已停止");
    return 0;
}