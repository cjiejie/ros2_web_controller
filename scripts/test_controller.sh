#!/bin/bash

# ROS2 Web控制器测试脚本
# 用于测试各个功能模块

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# API基础URL
API_URL="http://localhost:8527/api"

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
check_ros2_environment() {
    if [ -z "$ROS_DISTRO" ]; then
        print_error "ROS2环境未设置，请先source ROS2环境"
        return 1
    fi
    
    # 检查是否是ROS2版本
    if [[ "$ROS_DISTRO" == "noetic" ]] || [[ "$ROS_DISTRO" == "melodic" ]] || [[ "$ROS_DISTRO" == "kinetic" ]]; then
        print_error "检测到ROS1版本 ($ROS_DISTRO)，但项目需要ROS2"
        return 1
    fi
    
    print_success "ROS2环境已设置: $ROS_DISTRO"
    return 0
}

# 函数：测试API连接
test_connection() {
    print_info "测试API连接..."
    
    if curl -s -o /dev/null -w "%{http_code}" "$API_URL/topics/list" | grep -q "200"; then
        print_success "API连接正常"
        return 0
    else
        print_error "API连接失败"
        return 1
    fi
}

# 函数：测试速度控制
test_velocity_control() {
    print_info "测试速度控制..."
    
    # 测试前进
    print_info "测试前进..."
    if curl -s -X POST "$API_URL/control/velocity" \
         -H "Content-Type: application/json" \
         -d '{"linear": 0.5, "angular": 0}' | grep -q "success"; then
        print_success "前进命令发送成功"
    else
        print_error "前进命令发送失败"
    fi
    
    sleep 1
    
    # 测试停止
    print_info "测试停止..."
    if curl -s -X POST "$API_URL/control/velocity" \
         -H "Content-Type: application/json" \
         -d '{"linear": 0, "angular": 0}' | grep -q "success"; then
        print_success "停止命令发送成功"
    else
        print_error "停止命令发送失败"
    fi
}

# 函数：测试话题列表
test_topics_list() {
    print_info "测试话题列表..."
    
    response=$(curl -s "$API_URL/topics/list")
    if echo "$response" | grep -q "topics"; then
        print_success "话题列表获取成功"
        echo "可用话题:"
        echo "$response" | python3 -m json.tool
    else
        print_error "话题列表获取失败"
    fi
}

# 函数：测试命令发送
test_command_send() {
    print_info "测试命令发送..."
    
    # 测试有效命令 (ROS2命令)
    if curl -s -X POST "$API_URL/command/send" \
         -H "Content-Type: application/json" \
         -d '{"command": "ros2 topic list"}' | grep -q "success"; then
        print_success "命令发送成功"
    else
        print_error "命令发送失败"
    fi
    
    # 测试危险命令（应该被拒绝）
    print_info "测试危险命令拒绝..."
    if curl -s -X POST "$API_URL/command/send" \
         -H "Content-Type: application/json" \
         -d '{"command": "rm -rf /"}' | grep -q "error"; then
        print_success "危险命令正确被拒绝"
    else
        print_warning "危险命令未被拒绝（需要检查安全设置）"
    fi
}

# 函数：测试命令历史
test_command_history() {
    print_info "测试命令历史..."
    
    response=$(curl -s "$API_URL/command/history")
    if echo "$response" | grep -q "history"; then
        print_success "命令历史获取成功"
        echo "历史记录数量: $(echo "$response" | grep -o '"command"' | wc -l)"
    else
        print_error "命令历史获取失败"
    fi
}

# 函数：测试Web界面
test_web_interface() {
    print_info "测试Web界面..."
    
    if curl -s -o /dev/null -w "%{http_code}" "http://localhost:8527/" | grep -q "200"; then
        print_success "Web界面可访问"
    else
        print_error "Web界面无法访问"
    fi
}

# 函数：测试ROS2节点
test_ros2_nodes() {
    print_info "测试ROS2节点..."
    
    if ros2 node list > /dev/null 2>&1; then
        print_success "ROS2节点列表获取成功"
        echo "运行中的节点:"
        ros2 node list
    else
        print_error "ROS2节点列表获取失败"
    fi
}

# 函数：性能测试
test_performance() {
    print_info "测试性能..."
    
    # 测试连续命令发送
    print_info "测试连续命令发送（10次）..."
    start_time=$(date +%s.%N)
    
    for i in {1..10}; do
        curl -s -X POST "$API_URL/control/velocity" \
             -H "Content-Type: application/json" \
             -d '{"linear": 0.1, "angular": 0}' > /dev/null
    done
    
    end_time=$(date +%s.%N)
    duration=$(echo "$end_time - $start_time" | bc)
    avg_time=$(echo "scale=3; $duration / 10" | bc)
    
    print_success "平均响应时间: ${avg_time}s"
    
    if (( $(echo "$avg_time < 0.1" | bc -l) )); then
        print_success "性能测试通过"
    else
        print_warning "响应时间较长，可能需要优化"
    fi
}

# 函数：显示使用说明
show_usage() {
    echo "ROS2 Web控制器测试脚本"
    echo ""
    echo "用法: $0 [测试项目]"
    echo ""
    echo "测试项目:"
    echo "  all          运行所有测试"
    echo "  connection   测试API连接"
    echo "  velocity     测试速度控制"
    echo "  topics       测试话题列表"
    echo "  command      测试命令发送"
    echo "  history      测试命令历史"
    echo "  web          测试Web界面"
    echo "  nodes        测试ROS2节点"
    echo "  performance  性能测试"
    echo ""
    echo "示例:"
    echo "  $0 all       # 运行所有测试"
    echo "  $0 velocity  # 只测试速度控制"
}

# 函数：运行所有测试
run_all_tests() {
    print_info "开始运行所有测试..."
    
    # 检查ROS2环境
    if ! check_ros2_environment; then
        print_error "ROS2环境检查失败，跳过其他测试"
        return 1
    fi
    
    if ! test_connection; then
        print_error "连接测试失败，跳过其他测试"
        return 1
    fi
    
    test_velocity_control
    test_topics_list
    test_command_send
    test_command_history
    test_web_interface
    test_ros2_nodes
    test_performance
    
    print_success "所有测试完成"
}

# 主函数
main() {
    # 检查bc命令是否可用（用于性能测试）
    if ! command -v bc &> /dev/null; then
        print_warning "bc命令未安装，性能测试可能不准确"
    fi
    
    # 默认行为
    TEST_ACTION="all"
    
    # 解析命令行参数
    if [[ $# -gt 0 ]]; then
        case $1 in
            -h|--help)
                show_usage
                exit 0
                ;;
            all|connection|velocity|topics|command|history|web|nodes|performance)
                TEST_ACTION=$1
                shift
                ;;
            *)
                print_error "未知测试项目: $1"
                show_usage
                exit 1
                ;;
        esac
    fi
    
    # 执行相应测试
    case $TEST_ACTION in
        all)
            run_all_tests
            ;;
        connection)
            test_connection
            ;;
        velocity)
            if test_connection; then
                test_velocity_control
            fi
            ;;
        topics)
            if test_connection; then
                test_topics_list
            fi
            ;;
        command)
            if test_connection; then
                test_command_send
            fi
            ;;
        history)
            if test_connection; then
                test_command_history
            fi
            ;;
        web)
            test_web_interface
            ;;
        nodes)
            test_ros2_nodes
            ;;
        performance)
            if test_connection; then
                test_performance
            fi
            ;;
    esac
}

# 脚本入口
if [[ "${BASH_SOURCE[0]}" == "${0}" ]]; then
    main "$@"
fi