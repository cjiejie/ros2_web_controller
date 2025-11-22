#include "command_manager.h"
#include <rclcpp/rclcpp.hpp>
#include <fstream>
#include <chrono>
#include <sstream>

namespace ros_web_controller {

CommandManager::CommandManager(const std::string& config_file)
    : config_file_(config_file)
    , max_history_size_(10)
    , auto_save_config_(true) {
}

CommandManager::~CommandManager() {
    if (auto_save_config_ && !config_file_.empty()) {
        saveConfig(config_file_);
    }
}

bool CommandManager::initialize() {
    RCLCPP_INFO(rclcpp::get_logger("command_manager"), "正在初始化命令管理器...");
    
    // 如果指定了配置文件，尝试加载
    if (!config_file_.empty()) {
        if (!loadConfig(config_file_)) {
            RCLCPP_WARN(rclcpp::get_logger("command_manager"), "加载配置文件 %s 失败，使用默认配置", config_file_.c_str());
            loadDefaultConfig();
        }
    } else {
        loadDefaultConfig();
    }
    
    RCLCPP_INFO(rclcpp::get_logger("command_manager"), "命令管理器初始化完成");
    RCLCPP_INFO(rclcpp::get_logger("command_manager"), "  预设命令数量: %zu", preset_commands_.size());
    RCLCPP_INFO(rclcpp::get_logger("command_manager"), "  历史记录数量: %zu", command_history_.size());
    
    return true;
}

bool CommandManager::loadConfig(const std::string& config_file) {
    try {
        YAML::Node config = YAML::LoadFile(config_file);
        
        // 加载预设命令
        if (config["preset_commands"]) {
            preset_commands_.clear();
            
            for (const auto& item : config["preset_commands"]) {
                std::string button_id = item.first.as<std::string>();
                PresetCommand cmd;
                cmd.name = item.second["name"].as<std::string>("");
                cmd.command = item.second["command"].as<std::string>("");
                cmd.description = item.second["description"].as<std::string>("");
                
                if (validateCommand(cmd.command)) {
                    preset_commands_[button_id] = cmd;
                } else {
                    RCLCPP_WARN(rclcpp::get_logger("command_manager"), "预设命令 %s 验证失败，已跳过", button_id.c_str());
                }
            }
        }
        
        // 加载配置参数
        if (config["max_history_size"]) {
            max_history_size_ = config["max_history_size"].as<int>(10);
        }
        
        if (config["auto_save_config"]) {
            auto_save_config_ = config["auto_save_config"].as<bool>(true);
        }
        
        RCLCPP_INFO(rclcpp::get_logger("command_manager"), "成功加载配置文件: %s", config_file.c_str());
        return true;
        
    } catch (const YAML::Exception& e) {
        RCLCPP_ERROR(rclcpp::get_logger("command_manager"), "加载YAML配置文件失败: %s", e.what());
        return false;
    } catch (const std::exception& e) {
        RCLCPP_ERROR(rclcpp::get_logger("command_manager"), "加载配置文件失败: %s", e.what());
        return false;
    }
}

std::map<std::string, PresetCommand> CommandManager::getPresetCommands() const {
    return preset_commands_;
}

PresetCommand CommandManager::getPresetCommand(const std::string& button_id) const {
    auto it = preset_commands_.find(button_id);
    if (it != preset_commands_.end()) {
        return it->second;
    }
    return PresetCommand();
}

void CommandManager::addCommandHistory(const std::string& command, const std::string& result, bool success) {
    std::lock_guard<std::mutex> lock(history_mutex_);
    
    CommandHistory history;
    history.command = command;
    history.result = result;
    history.success = success;
    history.timestamp = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    
    command_history_.push_back(history);
    
    // 限制历史记录数量 
    while (command_history_.size() > static_cast<size_t>(max_history_size_)) {
        command_history_.erase(command_history_.begin());
    }
    
    RCLCPP_DEBUG(rclcpp::get_logger("command_manager"), "添加命令历史: %s, 结果: %s, 成功: %s", 
              command.c_str(), result.c_str(), success ? "是" : "否");
}

std::vector<CommandHistory> CommandManager::getRecentCommandHistory(int count) const {
    std::lock_guard<std::mutex> lock(history_mutex_);
    
    std::vector<CommandHistory> result;
    size_t start_idx = std::max(0, static_cast<int>(command_history_.size()) - count);
    
    for (size_t i = start_idx; i < command_history_.size(); ++i) {
        result.push_back(command_history_[i]);
    }
    
    return result;
}

bool CommandManager::updatePresetCommand(const std::string& button_id, const PresetCommand& command) {
    if (!validateCommand(command.command)) {
        RCLCPP_ERROR(rclcpp::get_logger("command_manager"), "更新预设命令失败: 命令格式无效");
        return false;
    }
    
    preset_commands_[button_id] = command;
    RCLCPP_INFO(rclcpp::get_logger("command_manager"), "更新预设命令 %s: %s", button_id.c_str(), command.name.c_str());
    
    return true;
}

bool CommandManager::saveConfig(const std::string& config_file) {
    std::string file_path = config_file.empty() ? config_file_ : config_file;
    
    if (file_path.empty()) {
        RCLCPP_ERROR(rclcpp::get_logger("command_manager"), "保存配置文件失败: 未指定文件路径");
        return false;
    }
    
    try {
        YAML::Node config;
        
        // 保存预设命令
        YAML::Node preset_node;
        for (const auto& item : preset_commands_) {
            YAML::Node cmd_node;
            cmd_node["name"] = item.second.name;
            cmd_node["command"] = item.second.command;
            cmd_node["description"] = item.second.description;
            preset_node[item.first] = cmd_node;
        }
        config["preset_commands"] = preset_node;
        
        // 保存配置参数
        config["max_history_size"] = max_history_size_;
        config["auto_save_config"] = auto_save_config_;
        
        // 写入文件
        std::ofstream fout(file_path);
        fout << config;
        fout.close();
        
        RCLCPP_INFO(rclcpp::get_logger("command_manager"), "成功保存配置文件: %s", file_path.c_str());
        return true;
        
    } catch (const YAML::Exception& e) {
        RCLCPP_ERROR(rclcpp::get_logger("command_manager"), "保存YAML配置文件失败: %s", e.what());
        return false;
    } catch (const std::exception& e) {
        RCLCPP_ERROR(rclcpp::get_logger("command_manager"), "保存配置文件失败: %s", e.what());
        return false;
    }
}

void CommandManager::loadDefaultConfig() {
    // 加载默认预设命令
    preset_commands_.clear();
    
    // 预设按钮1-6的默认配置 - 更新为ROS2命令
    preset_commands_["button1"] = {"启动导航", "source /home/unt/code/nav2_ws/install/setup.bash;ros2 launch nav2_bringup navigation_launch.py", "启动机器人导航功能"};
    preset_commands_["button2"] = {"关闭导航", "killall -9 lifecycle_manager_navigation bt_navigator controler_server planner_server behavior_server smoother_server map_server velocity_smoother waypoint_follow", "关闭导航所有节点"};   
    preset_commands_["button3"] = {"停止运动", "ros2 service call /stop_motion std_srvs/srv/Empty", "停止机器人所有运动"};
    preset_commands_["button4"] = {"重置定位", "ros2 service call /reset_localization std_srvs/srv/Empty", "重置机器人定位信息"};
    preset_commands_["button5"] = {"开始建图", "ros2 service call /start_mapping std_srvs/srv/Empty", "启动SLAM建图模式"};
    preset_commands_["button6"] = {"保存地图", "ros2 service call /save_map std_srvs/srv/Empty", "保存当前建图结果"};
    
    RCLCPP_INFO(rclcpp::get_logger("command_manager"), "已加载默认预设命令配置");
}

bool CommandManager::validateCommand(const std::string& command) const {
    // 简单的命令验证
    if (command.empty()) {
        return false;
    }
    
    // 检查是否包含危险命令
    std::vector<std::string> dangerous_commands = {
        "rm -rf", "sudo", "shutdown", "reboot", "dd ", "mkfs", "fdisk"
    };
    
    for (const auto& dangerous : dangerous_commands) {
        if (command.find(dangerous) != std::string::npos) {
            RCLCPP_WARN(rclcpp::get_logger("command_manager"), "检测到危险命令: %s", command.c_str());
            return false;
        }
    }
    
    // 检查是否以有效的ROS2命令开头
    if (command.find("ros2 service call") != 0 &&
        command.find("ros2 topic pub") != 0 &&
        command.find("ros2 topic echo") != 0 &&
        command.find("ros2 node info") != 0 &&
        command.find("ros2 param get") != 0 &&
        command.find("ros2 param set") != 0) {
        
        // 如果不是标准ROS2命令，记录警告但不拒绝
        RCLCPP_WARN(rclcpp::get_logger("command_manager"), "非标准ROS2命令: %s", command.c_str());
    }
    
    return true;
}

} // namespace ros_web_controller