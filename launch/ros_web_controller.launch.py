#!/usr/bin/env python3

from launch import LaunchDescription
from launch_ros.actions import Node
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from ament_index_python.packages import get_package_share_directory

def generate_launch_description():
    # 获取包共享目录
    package_dir = get_package_share_directory('ros_web_controller')
    
    # 参数设置
    web_port = LaunchConfiguration('web_port', default='8527')
    web_root = LaunchConfiguration('web_root', default=PathJoinSubstitution([package_dir, 'web']))
    config_file = LaunchConfiguration('config_file', default='')
    cmd_vel_topic = LaunchConfiguration('cmd_vel_topic', default='/cmd_vel')
    max_linear_velocity = LaunchConfiguration('max_linear_velocity', default='1.0')
    max_angular_velocity = LaunchConfiguration('max_angular_velocity', default='1.0')
    ros_spin_rate = LaunchConfiguration('ros_spin_rate', default='30')
    
    # 参数声明
    web_port_arg = DeclareLaunchArgument(
        'web_port',
        default_value='8527',
        description='Web服务器端口'
    )
    
    web_root_arg = DeclareLaunchArgument(
        'web_root',
        default_value=PathJoinSubstitution([package_dir, 'web']),
        description='Web根目录'
    )
    
    cmd_vel_topic_arg = DeclareLaunchArgument(
        'cmd_vel_topic',
        default_value='/cmd_vel',
        description='速度命令话题'
    )
    
    max_linear_velocity_arg = DeclareLaunchArgument(
        'max_linear_velocity',
        default_value='1.0',
        description='最大线速度'
    )
    
    max_angular_velocity_arg = DeclareLaunchArgument(
        'max_angular_velocity',
        default_value='1.0',
        description='最大角速度'
    )
    
    ros_spin_rate_arg = DeclareLaunchArgument(
        'ros_spin_rate',
        default_value='30',
        description='ROS旋转频率'
    )
    
    # 配置参数
    locomotion_cmd_topic = LaunchConfiguration('locomotion_cmd_topic', default='/locomotion_command')
    
    # 声明启动参数
    locomotion_cmd_topic_arg = DeclareLaunchArgument(
        'locomotion_cmd_topic',
        default_value='/locomotion_command',
        description='运动命令话题名称'
    )
    
    ros_web_controller_node = Node(
        package='ros_web_controller',
        executable='ros_web_controller_node',
        name='ros_web_controller',
        parameters=[{
            'locomotion_cmd_topic': locomotion_cmd_topic,
            'web_port': web_port,
            'web_root': web_root,
            'cmd_vel_topic': cmd_vel_topic,
            'max_linear_velocity': max_linear_velocity,
            'max_angular_velocity': max_angular_velocity,
            'ros_spin_rate': ros_spin_rate
        }]
    )
    
    return LaunchDescription([
        locomotion_cmd_topic_arg,
        web_port_arg,
        web_root_arg,
        cmd_vel_topic_arg,
        max_linear_velocity_arg,
        max_angular_velocity_arg,
        ros_spin_rate_arg,
        ros_web_controller_node
    ])