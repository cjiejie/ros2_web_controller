#ifndef ROS_WEB_CONTROLLER_COMMAND_MANAGER_H
#define ROS_WEB_CONTROLLER_COMMAND_MANAGER_H

#include <string>
#include <vector>
#include <map>
#include <mutex>
#include <yaml-cpp/yaml.h>

namespace ros_web_controller {

/**
 * @brief 预设命令结构体
 */
struct PresetCommand {
    std::string name;          // 命令名称
    std::string command;       // 命令内容
    std::string description;   // 命令描述
};

/**
 * @brief 命令历史记录结构体
 */
struct CommandHistory {
    std::string command;       // 命令内容
    std::string result;        // 执行结果
    double timestamp;          // 时间戳
    bool success;              // 是否成功
};

/**
 * @brief 命令管理器类
 * 管理预设命令、命令历史和自定义按钮配置
 */
class CommandManager {
public:
    /**
     * @brief 构造函数
     * @param config_file 配置文件路径
     */
    explicit CommandManager(const std::string& config_file = "");
    
    /**
     * @brief 析构函数
     */
    ~CommandManager();
    
    /**
     * @brief 初始化管理器
     * @return 初始化成功返回true
     */
    bool initialize();
    
    /**
     * @brief 加载配置文件
     * @param config_file 配置文件路径
     * @return 加载成功返回true
     */
    bool loadConfig(const std::string& config_file);
    
    /**
     * @brief 获取所有预设命令
     * @return 预设命令映射
     */
    std::map<std::string, PresetCommand> getPresetCommands() const;
    
    /**
     * @brief 获取指定预设命令
     * @param button_id 按钮ID
     * @return 预设命令，不存在返回空结构体
     */
    PresetCommand getPresetCommand(const std::string& button_id) const;
    
    /**
     * @brief 添加命令到历史记录
     * @param command 命令内容
     * @param result 执行结果
     * @param success 是否成功
     */
    void addCommandHistory(const std::string& command, const std::string& result, bool success);
    
    /**
     * @brief 获取最近的命令历史
     * @param count 要获取的历史记录数量
     * @return 命令历史列表
     */
    std::vector<CommandHistory> getRecentCommandHistory(int count = 10) const;
    
    /**
     * @brief 更新预设命令
     * @param button_id 按钮ID
     * @param command 新的预设命令
     * @return 更新成功返回true
     */
    bool updatePresetCommand(const std::string& button_id, const PresetCommand& command);
    
    /**
     * @brief 保存配置到文件
     * @param config_file 配置文件路径
     * @return 保存成功返回true
     */
    bool saveConfig(const std::string& config_file = "");
    
private:
    /**
     * @brief 加载默认配置
     */
    void loadDefaultConfig();
    
    /**
     * @brief 验证命令格式
     * @param command 命令字符串
     * @return 有效返回true
     */
    bool validateCommand(const std::string& command) const;
    
private:
    std::string config_file_;                    // 配置文件路径
    std::map<std::string, PresetCommand> preset_commands_; // 预设命令映射
    std::vector<CommandHistory> command_history_; // 命令历史记录
    mutable std::mutex history_mutex_;          // 历史记录互斥锁
    
    // 配置参数
    int max_history_size_;                      // 最大历史记录数量
    bool auto_save_config_;                    // 是否自动保存配置
};

} // namespace ros_web_controller

#endif // ROS_WEB_CONTROLLER_COMMAND_MANAGER_H