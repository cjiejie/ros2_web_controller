cmake_minimum_required(VERSION 3.8)
project(ros_web_controller)

# 检查编译器支持C++14
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# 设置C++标准
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 查找ROS2包
# 查找依赖包
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)

# 查找所需的系统库
find_package(Boost REQUIRED COMPONENTS system thread)
find_package(Threads REQUIRED)
find_package(yaml-cpp REQUIRED)

# 包含目录
include_directories(
  include
)

# 添加可执行文件
# 创建可执行文件
add_executable(ros_web_controller_node
  src/main.cpp
  src/web_controller.cpp
  src/ros_handler.cpp
  src/web_server.cpp
  src/command_manager.cpp
)

# 链接库
target_link_libraries(ros_web_controller_node
  ${rclcpp_LIBRARIES}
  ${geometry_msgs_LIBRARIES}
  ${std_msgs_LIBRARIES}
  ${std_srvs_LIBRARIES}
)

# 或者使用ament_target_dependencies（推荐方式）
ament_target_dependencies(ros_web_controller_node
  rclcpp
  geometry_msgs
  std_msgs
  std_srvs
)

# 链接系统库
target_link_libraries(${PROJECT_NAME}_node
  ${Boost_LIBRARIES}
  Threads::Threads
  ${YAML_CPP_LIBRARIES}
)

# 安装规则
install(TARGETS ${PROJECT_NAME}_node
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

install(DIRECTORY include/
  DESTINATION include/
)

install(DIRECTORY web/
  DESTINATION share/${PROJECT_NAME}/web
)

install(DIRECTORY config/
  DESTINATION share/${PROJECT_NAME}/config
)

install(DIRECTORY launch/
  DESTINATION share/${PROJECT_NAME}/launch
)

# 导出依赖
ament_export_dependencies(rclcpp geometry_msgs std_msgs std_srvs)
ament_export_include_directories(include)
ament_export_libraries(${PROJECT_NAME}_node)

# 安装启动文件
install(PROGRAMS
  scripts/start_controller.sh
  scripts/test_controller.sh
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()