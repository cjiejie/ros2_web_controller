#ifndef ROS_WEB_CONTROLLER_WEB_SERVER_H
#define ROS_WEB_CONTROLLER_WEB_SERVER_H

#include <string>
#include <functional>
#include <memory>
#include <vector>
#include <mutex>
#include <thread>

namespace ros_web_controller {

// 前向声明
class RosHandler;
class CommandManager;

/**
 * @brief HTTP请求结构体
 */
struct HttpRequest {
    std::string method;          // 请求方法 (GET, POST, etc.)
    std::string path;            // 请求路径
    std::string body;            // 请求体
    std::vector<std::pair<std::string, std::string>> headers; // 请求头
    std::vector<std::pair<std::string, std::string>> params;  // 查询参数
};

/**
 * @brief HTTP响应结构体
 */
struct HttpResponse {
    int status_code = 200;       // 状态码
    std::string content_type = "application/json"; // 内容类型
    std::string body;            // 响应体
    std::vector<std::pair<std::string, std::string>> headers; // 响应头
};

/**
 * @brief WebSocket消息结构体
 */
struct WebSocketMessage {
    std::string type;            // 消息类型
    std::string data;            // 消息数据
    std::string topic;           // 相关话题
    double timestamp;            // 时间戳
};

/**
 * @brief Web服务器类
 * 处理HTTP请求和WebSocket连接
 */
class WebServer {
public:
    /**
     * @brief 构造函数
     * @param port 监听端口
     * @param web_root 静态文件根目录
     */
    WebServer(int port, const std::string& web_root);
    
    /**
     * @brief 析构函数
     */
    ~WebServer();
    
    /**
     * @brief 初始化服务器
     * @param ros_handler ROS处理器指针
     * @param cmd_manager 命令管理器指针
     * @return 初始化成功返回true
     */
    bool initialize(RosHandler* ros_handler, CommandManager* cmd_manager);
    
    /**
     * @brief 启动服务器
     * @return 启动成功返回true
     */
    bool start();
    
    /**
     * @brief 停止服务器
     */
    void stop();
    
    /**
     * @brief 检查服务器是否正在运行
     * @return 正在运行返回true
     */
    bool isRunning() const { return running_; }
    
    /**
     * @brief 向所有WebSocket客户端广播消息
     * @param message 消息内容
     */
    void broadcastWebSocketMessage(const WebSocketMessage& message);
    
private:
    /**
     * @brief 处理HTTP请求
     * @param request HTTP请求
     * @return HTTP响应
     */
    HttpResponse handleHttpRequest(const HttpRequest& request);
    
    /**
     * @brief 处理WebSocket消息
     * @param message WebSocket消息
     */
    void handleWebSocketMessage(const WebSocketMessage& message);
    
    /**
     * @brief 处理运动控制API请求
     * @param request HTTP请求
     * @return HTTP响应
     */
    HttpResponse handleControlVelocity(const HttpRequest& request);
    
    /**
     * @brief 处理速度命令API请求
     * @param request HTTP请求
     * @return HTTP响应
     */
    HttpResponse handleVelocityCommand(const HttpRequest& request);
    
    /**
     * @brief 处理话题列表API请求
     * @param request HTTP请求
     * @return HTTP响应
     */
    HttpResponse handleTopicsList(const HttpRequest& request);
    
    /**
     * @brief 处理话题订阅API请求
     * @param request HTTP请求
     * @return HTTP响应
     */
    HttpResponse handleMonitorSubscribe(const HttpRequest& request);
    
    /**
     * @brief 处理命令发送API请求
     * @param request HTTP请求
     * @return HTTP响应
     */
    HttpResponse handleCommandSend(const HttpRequest& request);
    
    /**
     * @brief 处理命令历史API请求
     * @param request HTTP请求
     * @return HTTP响应
     */
    HttpResponse handleCommandHistory(const HttpRequest& request);
    
    /**
     * @brief 处理预设命令API请求
     * @param request HTTP请求
     * @return HTTP响应
     */
    HttpResponse handlePresetCommands(const HttpRequest& request);
    
    /**
     * @brief 处理预设命令执行API请求
     * @param request HTTP请求
     * @return HTTP响应
     */
    HttpResponse handleExecutePreset(const HttpRequest& request);
    
    /**
     * @brief 处理静态文件请求
     * @param path 文件路径
     * @return HTTP响应
     */
    HttpResponse handleStaticFile(const std::string& path);
    
    /**
     * @brief 创建JSON响应
     * @param data JSON数据
     * @param status_code HTTP状态码
     * @return HTTP响应
     */
    HttpResponse createJsonResponse(const std::string& data, int status_code = 200);
    
    /**
     * @brief 创建错误响应
     * @param message 错误消息
     * @param status_code HTTP状态码
     * @return HTTP响应
     */
    HttpResponse createErrorResponse(const std::string& message, int status_code = 400);
    
private:
    int port_;                           // 监听端口
    std::string web_root_;               // 静态文件根目录
    bool running_;                       // 运行状态
    
    RosHandler* ros_handler_;          // ROS处理器指针
    CommandManager* cmd_manager_;        // 命令管理器指针
    
    std::mutex websocket_mutex_;         // WebSocket连接互斥锁
    std::vector<void*> websocket_connections_; // WebSocket连接列表 (简化实现)
    
    // 简单的HTTP服务器实现（实际项目中应使用专业库）
    int server_socket_;                  // 服务器套接字
    std::thread server_thread_;          // 服务器线程
    
    /**
     * @brief 服务器主循环
     */
    void serverLoop();

    /**
     * @brief 处理单个客户端连接
     * @param client_socket 客户端套接字
     */
    void handleClient(int client_socket);
    
    /**
     * @brief 解析HTTP请求
     * @param raw_request 原始请求数据
     * @return HTTP请求结构体
     */
    HttpRequest parseHttpRequest(const std::string& raw_request);
    
    /**
     * @brief 构建HTTP响应
     * @param response HTTP响应结构体
     * @return 原始响应数据
     */
    std::string buildHttpResponse(const HttpResponse& response);
};

} // namespace ros_web_controller

#endif // ROS_WEB_CONTROLLER_WEB_SERVER_H