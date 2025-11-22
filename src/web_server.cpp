#include "web_server.h"
#include "ros_handler.h"
#include "command_manager.h"
#include <rclcpp/rclcpp.hpp>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <sstream>
#include <fstream>
#include <thread>
#include <cstring>

namespace ros_web_controller {

WebServer::WebServer(int port, const std::string& web_root)
    : port_(port)
    , web_root_(web_root)
    , running_(false)
    , ros_handler_(nullptr)
    , cmd_manager_(nullptr)
    , server_socket_(-1) {
}

WebServer::~WebServer() {
    stop();
}

bool WebServer::initialize(RosHandler* ros_handler, CommandManager* cmd_manager) {
    ros_handler_ = ros_handler;
    cmd_manager_ = cmd_manager;
    
    if (!ros_handler_ || !cmd_manager_) {
        RCLCPP_ERROR(rclcpp::get_logger("web_server"), "Web服务器初始化失败：无效的处理器指针");
        return false;
    }
    
    // 创建服务器套接字
    server_socket_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket_ < 0) {
        RCLCPP_ERROR(rclcpp::get_logger("web_server"), "创建服务器套接字失败: %s", strerror(errno));
        return false;
    }
    
    // 设置套接字选项
    int opt = 1;
    if (setsockopt(server_socket_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        RCLCPP_ERROR(rclcpp::get_logger("web_server"), "设置套接字选项失败: %s", strerror(errno));
        close(server_socket_);
        return false;
    }
    
    // 设置套接字为非阻塞模式
    int flags = fcntl(server_socket_, F_GETFL, 0);
    if (flags == -1) {
        RCLCPP_ERROR(rclcpp::get_logger("web_server"), "获取套接字标志失败: %s", strerror(errno));
        close(server_socket_);
        return false;
    }
    if (fcntl(server_socket_, F_SETFL, flags | O_NONBLOCK) == -1) {
        RCLCPP_ERROR(rclcpp::get_logger("web_server"), "设置套接字为非阻塞模式失败: %s", strerror(errno));
        close(server_socket_);
        return false;
    }
    
    // 绑定地址
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port_);
    
    if (bind(server_socket_, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        RCLCPP_ERROR(rclcpp::get_logger("web_server"), "绑定地址失败: %s", strerror(errno));
        close(server_socket_);
        return false;
    }
    
    // 监听连接
    if (listen(server_socket_, 10) < 0) {
        RCLCPP_ERROR(rclcpp::get_logger("web_server"), "监听连接失败: %s", strerror(errno));
        close(server_socket_);
        return false;
    }
    
    RCLCPP_INFO(rclcpp::get_logger("web_server"), "Web服务器初始化完成，监听端口: %d", port_);
    return true;
}

bool WebServer::start() {
    if (running_) {
        RCLCPP_WARN(rclcpp::get_logger("web_server"), "Web服务器已经在运行中");
        return true;
    }
    
    running_ = true;
    server_thread_ = std::thread(&WebServer::serverLoop, this);
    
    RCLCPP_INFO(rclcpp::get_logger("web_server"), "Web服务器启动完成");
    return true;
}

void WebServer::stop() {
    if (!running_) {
        return;
    }
    
    running_ = false;
    
    // 关闭服务器套接字
    if (server_socket_ >= 0) {
        close(server_socket_);
        server_socket_ = -1;
    }
    
    // 等待服务器线程结束
    if (server_thread_.joinable()) {
        server_thread_.join();
    }
    
    RCLCPP_INFO(rclcpp::get_logger("web_server"), "Web服务器已停止");
}

void WebServer::serverLoop() {
    RCLCPP_INFO(rclcpp::get_logger("web_server"), "Web服务器主循环启动");
    
    while (running_) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        // 接受客户端连接（非阻塞模式）
        int client_socket = accept(server_socket_, (struct sockaddr*)&client_addr, &client_len);
        
        if (client_socket < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // 没有客户端连接，等待一段时间后继续
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            } else if (running_) {
                RCLCPP_ERROR(rclcpp::get_logger("web_server"), "接受连接失败: %s", strerror(errno));
                continue;
            } else {
                // 服务器正在关闭，正常退出
                break;
            }
        }
        
        // 处理客户端请求
        std::thread client_thread([this, client_socket]() {
            handleClient(client_socket);
        });
        client_thread.detach();
    }
    
    RCLCPP_INFO(rclcpp::get_logger("web_server"), "Web服务器主循环结束");
}

void WebServer::handleClient(int client_socket) {
    char buffer[4096];
    int bytes_read = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
    
    if (bytes_read <= 0) {
        close(client_socket);
        return;
    }
    
    buffer[bytes_read] = '\0';
    std::string raw_request(buffer);
    
    // 解析HTTP请求
    HttpRequest request = parseHttpRequest(raw_request);
    
    // 处理请求
    HttpResponse response = handleHttpRequest(request);
    
    // 发送响应
    std::string raw_response = buildHttpResponse(response);
    send(client_socket, raw_response.c_str(), raw_response.length(), 0);
    
    close(client_socket);
}

HttpRequest WebServer::parseHttpRequest(const std::string& raw_request) {
    HttpRequest request;
    std::istringstream stream(raw_request);
    std::string line;
    
    // 解析请求行
    if (std::getline(stream, line)) {
        std::istringstream request_line(line);
        request_line >> request.method >> request.path;
        
        // 解析查询参数
        size_t query_pos = request.path.find('?');
        if (query_pos != std::string::npos) {
            std::string query_string = request.path.substr(query_pos + 1);
            request.path = request.path.substr(0, query_pos);
            
            // 简单的查询参数解析
            size_t pos = 0;
            while (pos < query_string.length()) {
                size_t eq_pos = query_string.find('=', pos);
                size_t amp_pos = query_string.find('&', pos);
                
                if (eq_pos != std::string::npos) {
                    std::string key = query_string.substr(pos, eq_pos - pos);
                    std::string value;
                    
                    if (amp_pos != std::string::npos && amp_pos > eq_pos) {
                        value = query_string.substr(eq_pos + 1, amp_pos - eq_pos - 1);
                        pos = amp_pos + 1;
                    } else {
                        value = query_string.substr(eq_pos + 1);
                        pos = query_string.length();
                    }
                    
                    request.params.push_back({key, value});
                } else {
                    break;
                }
            }
        }
    }
    
    // 解析请求头
    while (std::getline(stream, line) && line != "\r") {
        size_t colon_pos = line.find(':');
        if (colon_pos != std::string::npos) {
            std::string key = line.substr(0, colon_pos);
            std::string value = line.substr(colon_pos + 1);
            
            // 去除前后空格
            value.erase(0, value.find_first_not_of(" \t\r\n"));
            value.erase(value.find_last_not_of(" \t\r\n") + 1);
            
            request.headers.push_back({key, value});
        }
    }
    
    // 解析请求体
    std::string body;
    while (std::getline(stream, line)) {
        body += line + "\n";
    }
    if (!body.empty() && body.back() == '\n') {
        body.pop_back();
    }
    request.body = body;
    
    return request;
}

std::string WebServer::buildHttpResponse(const HttpResponse& response) {
    std::ostringstream stream;
    
    // 状态行
    stream << "HTTP/1.1 " << response.status_code << " ";
    switch (response.status_code) {
        case 200: stream << "OK"; break;
        case 400: stream << "Bad Request"; break;
        case 404: stream << "Not Found"; break;
        case 500: stream << "Internal Server Error"; break;
        default: stream << "Unknown"; break;
    }
    stream << "\r\n";
    
    // 响应头 - 增强CORS支持
    stream << "Content-Type: " << response.content_type << "\r\n";
    stream << "Content-Length: " << response.body.length() << "\r\n";
    stream << "Access-Control-Allow-Origin: *\r\n";
    stream << "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n";
    stream << "Access-Control-Allow-Headers: Content-Type, Authorization, X-Requested-With\r\n";
    stream << "Access-Control-Allow-Credentials: true\r\n";
    
    // 自定义响应头
    for (const auto& header : response.headers) {
        stream << header.first << ": " << header.second << "\r\n";
    }
    
    stream << "\r\n";  // 空行表示头部结束
    
    // 响应体
    stream << response.body;
    
    return stream.str();
}

HttpResponse WebServer::handleHttpRequest(const HttpRequest& request) {
    // 处理跨域预检请求
    if (request.method == "OPTIONS") {
        HttpResponse response;
        response.status_code = 200;
        response.body = "";
        return response;
    }
    
    // 路由分发
    if (request.path == "/api/control/velocity" && request.method == "POST") {
        return handleControlVelocity(request);
    } else if (request.path == "/api/topics/list" && request.method == "GET") {
        return handleTopicsList(request);
    } else if (request.path == "/api/monitor/subscribe" && request.method == "POST") {
        return handleMonitorSubscribe(request);
    } else if (request.path == "/api/command/send" && request.method == "POST") {
        return handleCommandSend(request);
    } else if (request.path == "/api/command/history" && request.method == "GET") {
        return handleCommandHistory(request);
    } else if (request.path == "/api/command/preset" && request.method == "GET") {
        return handlePresetCommands(request);
    } else if (request.path == "/api/command/execute_preset" && request.method == "POST") {
        return handleExecutePreset(request);
    } else if (request.path == "/" || request.path.find("/index.html") != std::string::npos) {
        return handleStaticFile("/index.html");
    } else if (request.path.find("/api/") == 0) {
        return createErrorResponse("API 不存在", 404);
    } else {
        return handleStaticFile(request.path);
    }
}

HttpResponse WebServer::handleControlVelocity(const HttpRequest& request) {
    if (!ros_handler_) {
        return createErrorResponse("ROS处理器不可用");
    }
    
    try {
        // 简单的JSON解析（实际项目中应使用专业JSON库）
        double vx = 0.0, vy = 0.0, vw = 0.0;
        
        // 提取vx值
        size_t vx_pos = request.body.find("\"vx\":");
        if (vx_pos != std::string::npos) {
            size_t value_start = request.body.find_first_of("0123456789.-", vx_pos + 5);
            size_t value_end = request.body.find_first_not_of("0123456789.-", value_start);
            if (value_start != std::string::npos) {
                vx = std::stod(request.body.substr(value_start, value_end - value_start));
            }
        }
        
        // 提取vy值
        size_t vy_pos = request.body.find("\"vy\":");
        if (vy_pos != std::string::npos) {
            size_t value_start = request.body.find_first_of("0123456789.-", vy_pos + 5);
            size_t value_end = request.body.find_first_not_of("0123456789.-", value_start);
            if (value_start != std::string::npos) {
                vy = std::stod(request.body.substr(value_start, value_end - value_start));
            }
        }
        
        // 提取vw值
        size_t vw_pos = request.body.find("\"vw\":");
        if (vw_pos != std::string::npos) {
            size_t value_start = request.body.find_first_of("0123456789.-", vw_pos + 5);
            size_t value_end = request.body.find_first_not_of("0123456789.-", value_start);
            if (value_start != std::string::npos) {
                vw = std::stod(request.body.substr(value_start, value_end - value_start));
            }
        }
        
        // 发布速度命令
        ros_handler_->publishVelocity(vx, vy, vw);
        
        return createJsonResponse("{\"status\":\"success\",\"message\":\"速度命令已发送\"}");
        
    } catch (const std::exception& e) {
        return createErrorResponse(std::string("解析请求失败: ") + e.what());
    }
}


HttpResponse WebServer::handleTopicsList(const HttpRequest& request) {
    (void)request; // 标记参数为已使用，消除警告
    if (!ros_handler_) {
        return createErrorResponse("ROS处理器不可用");
    }
    
    try {
        std::vector<std::string> topics = ros_handler_->getAvailableTopics();
        
        // 构建JSON响应 - 确保总是返回有效的JSON
        std::string json = "{\"topics\":[";
        for (size_t i = 0; i < topics.size(); ++i) {
            if (i > 0) json += ",";
            // 转义特殊字符
            std::string escaped_topic = topics[i];
            // 简单的转义处理
            size_t pos = 0;
            while ((pos = escaped_topic.find("\"", pos)) != std::string::npos) {
                escaped_topic.replace(pos, 1, "\\\"");
                pos += 2;
            }
            json += "\"" + escaped_topic + "\"";
        }
        json += "]}";
        
        return createJsonResponse(json);
        
    } catch (const std::exception& e) {
        return createErrorResponse(std::string("获取话题列表失败: ") + e.what());
    }
}

HttpResponse WebServer::handleMonitorSubscribe(const HttpRequest& request) {
    if (!ros_handler_) {
        return createErrorResponse("ROS处理器不可用");
    }
    
    try {
        // 提取topic值
        size_t topic_pos = request.body.find("\"topic\":");
        if (topic_pos == std::string::npos) {
            return createErrorResponse("缺少topic参数");
        }
        
        size_t quote_start = request.body.find("\"", topic_pos + 7);
        size_t quote_end = request.body.find("\"", quote_start + 1);
        if (quote_start == std::string::npos || quote_end == std::string::npos) {
            return createErrorResponse("无效的topic参数");
        }
        
        std::string topic = request.body.substr(quote_start + 1, quote_end - quote_start - 1);
        
        // 订阅话题（这里简化处理，实际应使用回调函数）
        bool success = ros_handler_->subscribeTopic(topic, [](const std::string& topic, double value, double timestamp) {
            (void)topic; (void)value; (void)timestamp; // 标记参数为已使用，消除警告
            // 这里应该通过WebSocket发送数据给客户端
            // 实际项目中应实现WebSocket消息发送逻辑
        });
        
        if (success) {
            return createJsonResponse("{\"status\":\"success\",\"message\":\"话题订阅成功\"}");
        } else {
            return createErrorResponse("话题订阅失败");
        }
        
    } catch (const std::exception& e) {
        return createErrorResponse(std::string("处理请求失败: ") + e.what());
    }
}

HttpResponse WebServer::handleCommandSend(const HttpRequest& request) {
    if (!cmd_manager_ || !ros_handler_) {
        return createErrorResponse("命令管理器或ROS处理器不可用");
    }
    
    try {
        // 提取command值
        size_t command_pos = request.body.find("\"command\":");
        if (command_pos == std::string::npos) {
            return createErrorResponse("缺少command参数");
        }
        
        size_t quote_start = request.body.find("\"", command_pos + 9);
        size_t quote_end = request.body.find("\"", quote_start + 1);
        if (quote_start == std::string::npos || quote_end == std::string::npos) {
            return createErrorResponse("无效的command参数");
        }
        
        std::string command = request.body.substr(quote_start + 1, quote_end - quote_start - 1);
        
        // 真正执行命令
        std::string result = ros_handler_->executeCommand(command);
        bool success = (result.find("失败") == std::string::npos && 
                       result.find("不支持") == std::string::npos);
        
        // 添加到历史记录
        cmd_manager_->addCommandHistory(command, result, success);
        
        return createJsonResponse("{\"status\":\"success\",\"result\":\"" + result + "\"}");
        
    } catch (const std::exception& e) {
        return createErrorResponse(std::string("处理请求失败: ") + e.what());
    }
}

HttpResponse WebServer::handleCommandHistory(const HttpRequest& request) {
    (void)request; // 标记参数为已使用，消除警告
    if (!cmd_manager_) {
        return createErrorResponse("命令管理器不可用");
    }
    
    auto history = cmd_manager_->getRecentCommandHistory(10);
    
    // 构建JSON响应
    std::string json = "{\"history\":[";
    for (size_t i = 0; i < history.size(); ++i) {
        if (i > 0) json += ",";
        json += "{";
        json += "\"command\":\"" + history[i].command + "\",";
        json += "\"result\":\"" + history[i].result + "\",";
        json += "\"success\":" + std::string(history[i].success ? "true" : "false") + ",";
        json += "\"timestamp\":" + std::to_string(history[i].timestamp);
        json += "}";
    }
    json += "]}";
    
    return createJsonResponse(json);
}

HttpResponse WebServer::handlePresetCommands(const HttpRequest& request) {
    (void)request; // 标记参数为已使用，消除警告
    if (!cmd_manager_) {
        return createErrorResponse("命令管理器不可用");
    }
    
    auto preset_commands = cmd_manager_->getPresetCommands();
    
    // 构建JSON响应
    std::string json = "{\"preset_commands\":{";
    bool first = true;
    for (const auto& [button_id, command] : preset_commands) {
        if (!first) json += ",";
        first = false;
        
        json += "\"" + button_id + "\":{";
        json += "\"name\":\"" + command.name + "\",";
        json += "\"command\":\"" + command.command + "\",";
        json += "\"description\":\"" + command.description + "\"";
        json += "}";
    }
    json += "}}";
    
    return createJsonResponse(json);
}

HttpResponse WebServer::handleExecutePreset(const HttpRequest& request) {
    if (!cmd_manager_ || !ros_handler_) {
        return createErrorResponse("命令管理器或ROS处理器不可用");
    }
    
    try {
        // 提取button_id值
        size_t button_id_pos = request.body.find("\"button_id\":");
        if (button_id_pos == std::string::npos) {
            return createErrorResponse("缺少button_id参数");
        }
        
        size_t quote_start = request.body.find("\"", button_id_pos + 11);
        size_t quote_end = request.body.find("\"", quote_start + 1);
        if (quote_start == std::string::npos || quote_end == std::string::npos) {
            return createErrorResponse("无效的button_id参数");
        }
        
        std::string button_id = request.body.substr(quote_start + 1, quote_end - quote_start - 1);
        
        // 通过button_id获取预设命令
        auto preset_command = cmd_manager_->getPresetCommand(button_id);
        if (preset_command.command.empty()) {
            return createErrorResponse("未找到对应的预设命令: " + button_id);
        }
        
        // 执行命令
        std::string result = ros_handler_->executeCommand(preset_command.command);
        bool success = (result.find("失败") == std::string::npos && 
                       result.find("不支持") == std::string::npos);
        
        // 添加到历史记录
        cmd_manager_->addCommandHistory(preset_command.command, result, success);
        
        return createJsonResponse("{\"status\":\"success\",\"result\":\"" + result + "\",\"command\":\"" + preset_command.command + "\"}");
        
    } catch (const std::exception& e) {
        return createErrorResponse(std::string("处理请求失败: ") + e.what());
    }
}

HttpResponse WebServer::handleStaticFile(const std::string& path) {
    std::string file_path = web_root_ + path;
    if (path == "/") {
        file_path = web_root_ + "/index.html";
    }
    
    std::ifstream file(file_path, std::ios::binary);
    if (!file.is_open()) {
        return createErrorResponse("文件不存在: " + path, 404);
    }
    
    std::string content((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
    
    HttpResponse response;
    response.status_code = 200;
    
    // 根据文件扩展名设置内容类型
    if (file_path.find(".html") != std::string::npos) {
        response.content_type = "text/html";
    } else if (file_path.find(".css") != std::string::npos) {
        response.content_type = "text/css";
    } else if (file_path.find(".js") != std::string::npos) {
        response.content_type = "application/javascript";
    } else if (file_path.find(".json") != std::string::npos) {
        response.content_type = "application/json";
    } else {
        response.content_type = "text/plain";
    }
    
    response.body = content;
    return response;
}

HttpResponse WebServer::createJsonResponse(const std::string& data, int status_code) {
    HttpResponse response;
    response.status_code = status_code;
    response.content_type = "application/json";
    response.body = data;
    return response;
}

HttpResponse WebServer::createErrorResponse(const std::string& message, int status_code) {
    std::string json = "{\"status\":\"error\",\"message\":\"" + message + "\"}";
    return createJsonResponse(json, status_code);
}

void WebServer::broadcastWebSocketMessage(const WebSocketMessage& message) {
    (void)message; // 标记参数为已使用，消除警告
    // WebSocket广播功能的简化实现
    // 实际项目中应使用专业的WebSocket库
    std::lock_guard<std::mutex> lock(websocket_mutex_);
    // 这里应该实现WebSocket消息广播
    // 实际项目中应实现WebSocket消息发送逻辑
}

void WebServer::handleWebSocketMessage(const WebSocketMessage& message) {
    (void)message; // 标记参数为已使用，消除警告
    // 处理WebSocket消息
    // 这里应该实现WebSocket消息处理逻辑
    // 实际项目中应实现WebSocket消息处理逻辑
}

} // namespace ros_web_controller