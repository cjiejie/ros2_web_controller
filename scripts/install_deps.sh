# 依赖安装脚本
# 用于安装ROS2 Web控制器所需的依赖

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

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

# 检查系统版本
check_system() {
    if [ -f /etc/os-release ]; then
        . /etc/os-release
        OS=$NAME
        VER=$VERSION_ID
        print_info "检测到系统: $OS $VER"
    else
        print_error "无法检测系统版本"
        exit 1
    fi
}

# 检查ROS2版本
check_ros2_version() {
    if [ -z "$ROS_DISTRO" ]; then
        print_error "ROS2未安装，请先安装ROS2"
        print_info "支持的ROS2版本: Humble, Iron, Rolling"
        exit 1
    fi
    
    # 检查是否是ROS2版本
    if [[ "$ROS_DISTRO" == "noetic" ]] || [[ "$ROS_DISTRO" == "melodic" ]] || [[ "$ROS_DISTRO" == "kinetic" ]]; then
        print_error "检测到ROS1版本 ($ROS_DISTRO)，但项目需要ROS2"
        print_info "请切换到ROS2环境，例如: source /opt/ros/humble/setup.bash"
        exit 1
    fi
    
    print_success "检测到ROS2版本: $ROS_DISTRO"
}

# 安装ROS2依赖
install_ros2_deps() {
    print_info "安装ROS2依赖..."
    
    # 检查ROS2是否已安装
    check_ros2_version
    
    # 安装必要的ROS2包
    sudo apt-get update
    sudo apt-get install -y \
        ros-$ROS_DISTRO-geometry-msgs \
        ros-$ROS_DISTRO-std-msgs \
        ros-$ROS_DISTRO-std-srvs \
        ros-$ROS_DISTRO-rosgraph-msgs \
        ros-$ROS_DISTRO-topic-tools \
        ros-$ROS_DISTRO-rclcpp \
        ros-$ROS_DISTRO-rclpy \
        ros-$ROS_DISTRO-ament-cmake \
        ros-$ROS_DISTRO-ros2launch
    
    print_success "ROS2依赖安装完成"
}

# 安装系统依赖
install_system_deps() {
    print_info "安装系统依赖..."
    
    sudo apt-get update
    sudo apt-get install -y \
        build-essential \
        cmake \
        git \
        wget \
        curl \
        libboost-all-dev \
        libyaml-cpp-dev \
        libssl-dev \
        libcurl4-openssl-dev \
        python3-pip \
        python3-venv
    
    print_success "系统依赖安装完成"
}

# 安装YAML-CPP库
install_yaml_cpp() {
    print_info "安装YAML-CPP库..."
    
    # 检查是否已安装
    if pkg-config --exists yaml-cpp; then
        print_success "YAML-CPP已安装"
        return 0
    fi
    
    # 下载并编译YAML-CPP
    cd /tmp
    git clone https://github.com/jbeder/yaml-cpp.git
    cd yaml-cpp
    mkdir build && cd build
    cmake -DYAML_BUILD_SHARED_LIBS=ON ..
    make -j$(nproc)
    sudo make install
    sudo ldconfig
    
    # 清理
    cd /
    rm -rf /tmp/yaml-cpp
    
    print_success "YAML-CPP安装完成"
}

# 安装Python依赖
install_python_deps() {
    print_info "安装Python依赖..."
    
    # 安装colcon构建工具
    sudo apt-get install -y python3-colcon-common-extensions
    
    # 安装其他Python包
    pip3 install --user flask flask-cors requests
    
    print_success "Python依赖安装完成"
}

# 检查网络连接
check_network() {
    print_info "检查网络连接..."
    
    if ping -c 1 google.com &> /dev/null; then
        print_success "网络连接正常"
        return 0
    else
        print_error "网络连接失败"
        return 1
    fi
}

# 主函数
main() {
    print_info "开始安装ROS2 Web控制器依赖..."
    
    # 检查是否为root用户
    if [ "$EUID" -eq 0 ]; then
        print_error "请不要以root用户运行此脚本"
        exit 1
    fi
    
    # 检查系统
    check_system
    
    # 检查网络
    if ! check_network; then
        print_warning "网络连接失败，跳过需要网络的安装步骤"
    fi
    
    # 安装依赖
    install_system_deps
    install_ros2_deps
    install_yaml_cpp
    install_python_deps
    
    print_success "所有依赖安装完成！"
    print_info "现在可以编译ROS2包了："
    print_info "  cd /home/unt/code/web"
    print_info "  colcon build --packages-select ros_web_controller"
    print_info "  source install/setup.bash"
    print_info ""
    print_info "启动控制器："
    print_info "  ros2 launch ros_web_controller ros_web_controller.launch.py"
}

# 脚本入口
if [[ "${BASH_SOURCE[0]}" == "${0}" ]]; then
    main "$@"
fi