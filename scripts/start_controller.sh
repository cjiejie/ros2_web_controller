#!/bin/bash

# ROS2 Web控制器启动脚本
# 该脚本用于快速启动ROS2 Web控制器

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# 函数：打印带颜色的信息
print_info() {
    echo -e "${BLUE}[INFO]${NC} $1"
}

print_success() {
    echo -e "${GREEN}[SUCCESS]${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}[WARNING]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# 函数：检查ROS2环境
check_ros_environment() {
    if [ -z "$ROS_DISTRO" ]; then
        print_error "ROS2环境未设置，请先source ROS2环境"
        print_info "例如: source /opt/ros/humble/setup.bash"
        return 1
    fi
    
    # 检查是否是ROS2版本
    if [[ "$ROS_DISTRO" == "noetic" ]] || [[ "$ROS_DISTRO" == "melodic" ]] || [[ "$ROS_DISTRO" == "kinetic" ]]; then
        print_error "检测到ROS1版本 ($ROS_DISTRO)，但项目需要ROS2"
        print_info "请切换到ROS2环境，例如: source /opt/ros/humble/setup.bash"
        return 1
    fi
    
    print_success "ROS2环境已设置: $ROS_DISTRO"
    return 0
}

# 函数：自动source当前工作空间
source_current_workspace() {
    local workspace_root="$PWD"
    
    # 向上查找包含install目录的工作空间根目录
    while [ "$workspace_root" != "/" ]; do
        if [ -d "$workspace_root/install" ] && [ -f "$workspace_root/install/setup.bash" ]; then
            print_info "找到工作空间: $workspace_root"
            source "$workspace_root/install/setup.bash"
            print_success "已source工作空间环境"
            return 0
        fi
        workspace_root=$(dirname "$workspace_root")
    done
    
    print_warning "未找到当前目录的工作空间，尝试使用默认工作空间"
    return 1
}

# 函数：检查工作空间
check_workspace() {
    # 先尝试自动source当前工作空间
    if ! source_current_workspace; then
        # 如果自动source失败，检查是否已有AMENT_PREFIX_PATH
        if [ -z "$AMENT_PREFIX_PATH" ]; then
            print_error "工作空间环境未设置"
            print_info "请确保："
            print_info "1. 已source ROS2基础环境 (如: source /opt/ros/$ROS_DISTRO/setup.bash)"
            print_info "2. 在当前工作空间目录中运行此脚本"
            return 1
        fi
    fi
    
    # 检查包是否存在 (ROS2使用colcon list)
    if ! ros2 pkg list | grep -q "^ros_web_controller$"; then
        print_error "找不到ros_web_controller包"
        print_info "请确保包已编译并source工作空间"
        return 1
    fi
    
    print_success "工作空间检查通过"
    return 0
}

# 函数：编译包
build_package() {
    print_info "正在编译ros_web_controller包..."
    
    # 保存当前目录
    local original_dir="$PWD"
    
    # 向上查找工作空间根目录
    local workspace_root="$PWD"
    while [ "$workspace_root" != "/" ]; do
        if [ -d "$workspace_root/src" ] && [ -d "$workspace_root/build" ]; then
            break
        fi
        workspace_root=$(dirname "$workspace_root")
    done
    
    if [ "$workspace_root" == "/" ]; then
        print_error "无法找到工作空间根目录"
        return 1
    fi
    
    cd "$workspace_root" || {
        print_error "无法切换到工作空间目录: $workspace_root"
        return 1
    }
    
    # 使用colcon编译 (ROS2标准构建工具)
    colcon build --packages-select ros_web_controller || {
        print_error "编译失败"
        cd "$original_dir"
        return 1
    }
    
    print_success "编译完成"
    
    # Source工作空间
    source install/setup.bash
    
    # 返回原目录
    cd "$original_dir"
    
    return 0
}

# 函数：启动控制器
start_controller() {
    print_info "正在启动ROS2 Web控制器..."
    
    # ROS2不需要单独的roscore，直接启动节点
    # 检查是否已有ROS2守护进程运行
    if ! ros2 node list > /dev/null 2>&1; then
        print_warning "ROS2守护进程未运行，将自动启动"
        # ROS2会自动启动守护进程，无需手动干预
    fi
    
    # 启动控制器 (ROS2使用ros2 launch)
    ros2 launch ros_web_controller ros_web_controller.launch.py
}

# 函数：显示使用说明
show_usage() {
    echo "ROS2 Web控制器启动脚本"
    echo ""
    echo "用法: $0 [选项]"
    echo ""
    echo "选项:"
    echo "  -h, --help      显示帮助信息"
    echo "  -b, --build     编译包（默认）"
    echo "  -s, --start     直接启动（不编译）"
    echo "  -r, --restart   重新启动"
    echo "  -c, --check     检查环境"
    echo ""
    echo "示例:"
    echo "  $0              # 编译并启动"
    echo "  $0 -s           # 直接启动"
    echo "  $0 -r           # 重新编译并启动"
    echo ""
    echo "启动后，请在浏览器中访问:"
    echo "  http://localhost:8527"
    echo "  http://<机器人IP>:8527"
}

# 函数：检查环境
check_environment() {
    print_info "检查环境..."
    
    if ! check_ros_environment; then
        return 1
    fi
    
    if ! check_workspace; then
        return 1
    fi
    
    print_success "环境检查通过"
    return 0
}

# 主函数
main() {
    # 默认行为
    ACTION="build_and_start"
    
    # 解析命令行参数
    while [[ $# -gt 0 ]]; do
        case $1 in
            -h|--help)
                show_usage
                exit 0
                ;;
            -b|--build)
                ACTION="build_and_start"
                shift
                ;;
            -s|--start)
                ACTION="start_only"
                shift
                ;;
            -r|--restart)
                ACTION="restart"
                shift
                ;;
            -c|--check)
                ACTION="check_only"
                shift
                ;;
            *)
                print_error "未知选项: $1"
                show_usage
                exit 1
                ;;
        esac
    done
    
    # 执行相应操作
    case $ACTION in
        check_only)
            check_environment
            ;;
        build_and_start)
            if check_environment && build_package; then
                start_controller
            else
                print_error "启动失败"
                exit 1
            fi
            ;;
        start_only)
            if check_environment; then
                start_controller
            else
                print_error "启动失败"
                exit 1
            fi
            ;;
        restart)
            print_info "正在重新启动..."
            # 停止现有进程 (ROS2使用节点名)
            pkill -f "ros_web_controller_node" || true
            sleep 2
            
            if check_environment && build_package; then
                start_controller
            else
                print_error "重新启动失败"
                exit 1
            fi
            ;;
    esac
}

# 脚本入口
if [[ "${BASH_SOURCE[0]}" == "${0}" ]]; then
    main "$@"
fi