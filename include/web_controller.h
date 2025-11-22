#ifndef ROS_WEB_CONTROLLER_WEB_CONTROLLER_H
#define ROS_WEB_CONTROLLER_WEB_CONTROLLER_H

#include <rclcpp/rclcpp.hpp>
#include <memory>
#include <string>
#include <thread>
#include <atomic>

namespace ros_web_controller {

// 前向声明
class WebServer;
class RosHandler;
class CommandManager;

/**
 * @brief ROS2 Web控制器主类
 * 负责协调Web服务器、ROS处理模块和命令管理器
 */
class WebController : public rclcpp::Node {
public:
    /**
     * @brief 构造函数
     * @param options ROS2节点选项
     */
    explicit WebController(const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
    
    /**
     * @brief 析构函数
     */
    ~WebController();
    
    /**
     * @brief 初始化控制器
     * @return 初始化成功返回true
     */
    bool initialize();
    
    /**
     * @brief 启动控制器
     */
    void start();
    
    /**
     * @brief 停止控制器
     */
    void stop();
    
    /**
     * @brief 检查控制器是否正在运行
     * @return 正在运行返回true
     */
    bool isRunning() const { return running_; }
    
private:
    /**
     * @brief 加载配置参数
     * @return 加载成功返回true
     */
    bool loadParameters();
    
    /**
     * @brief ROS主循环
     */
    void rosSpinLoop();
    
private:
    std::unique_ptr<WebServer> web_server_;    // Web服务器
    std::unique_ptr<RosHandler> ros_handler_;  // ROS处理器
    std::unique_ptr<CommandManager> cmd_manager_; // 命令管理器
    
    std::thread ros_spin_thread_;            // ROS旋转线程
    std::atomic<bool> running_;              // 运行状态标志
    
    // 配置参数
    int web_port_;                           // Web服务器端口
    std::string web_root_;                   // Web根目录
    int ros_spin_rate_;                      // ROS旋转频率
};

} // namespace ros_web_controller

#endif // ROS_WEB_CONTROLLER_WEB_CONTROLLER_H