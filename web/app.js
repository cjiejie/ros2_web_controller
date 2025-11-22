// ROS Web控制器主应用
class ROSWebController {
    constructor() {
        // 从localStorage读取配置的API地址
        const savedApiUrl = localStorage.getItem('ros_api_url');
        
        if (savedApiUrl) {
            this.apiUrl = savedApiUrl;
        } else {
            // 智能检测API地址
            this.apiUrl = this.detectApiUrl();
        }
        
        this.currentPage = 'control';
        this.isConnected = false;
        this.currentMove = null;
        this.moveInterval = null;
        this.touchStartTime = 0;
        this.lastConnectionMessage = null;
        this.connectionFailCount = 0;
        this.checkingConnection = false;
        this.connectionStatusTimeout = null;
        this.chart = null;
        this.chartData = [];
        this.maxDataPoints = 200;
        this.dataInterval = null;
        
        // 新增：监控机制相关变量
        this.lastSentVelocity = { vx: 0, vy: 0, vw: 0 }; // 最后发送的速度
        this.isButtonPressed = false; // 按钮是否按下状态
        this.lastButtonDirection = null; // 最后按下的按钮方向
        this.monitorInterval = null; // 监控定时器
        this.monitorEnabled = true; // 监控是否启用
        this.velocitySafetyCheckCount = 0; // 安全检查计数
        
        this.presetCommands = {}; // 存储从服务器获取的预设命令

        console.log('使用的API地址:', this.apiUrl);
        
        // 延迟设置初始连接状态，避免闪烁
        setTimeout(() => {
            this.setConnectionStatus(false, '正在连接...');
        }, 100);
        
        // 初始化应用
        this.initializeApp();
    }

    async initializeApp() {
        // 设置全局控制器实例
        window.controller = this;
        
        // 设置事件监听器
        this.setupEventListeners();
        
        // 设置触摸事件
        this.setupTouchEvents();
        
        // 初始化监控图表
        this.initializeChart();
        this.updateChart();
        
        // 初始化速度显示
        this.updateSpeedDisplay();
        
        // 加载预设命令
        await this.loadPresetCommands();
        
        // 延迟检查连接状态，避免立即检查导致的闪烁
        setTimeout(() => {
            this.checkConnection();
        }, 1000);
        
        // 等待连接检查完成后再启动速度安全监控
        setTimeout(() => {
            this.startVelocityMonitor();
        }, 2000);
        
        // 进一步减少连接检查频率，改为每30秒检查一次
        setInterval(() => this.checkConnection(), 30000);
    }
    
    // 启动速度安全监控
    startVelocityMonitor() {
        if (this.monitorInterval) {
            clearInterval(this.monitorInterval);
        }
        
        // 降低监控频率，改为每2秒检查一次，避免过于频繁
        this.monitorInterval = setInterval(() => {
            this.checkVelocitySafety();
        }, 500);
        
        console.log('速度安全监控已启动（0.5秒间隔）');
    }
    
    // 检查速度安全性 - 修复逻辑错误
    checkVelocitySafety() {
        if (!this.monitorEnabled) return;
        
        // 只有在已连接状态下才进行安全检查
        if (!this.isConnected) {
            return;
        }
        
        this.velocitySafetyCheckCount++;
        
        // 检查是否有按钮处于激活状态（更准确的判断）
        const isAnyButtonActive = this.isAnyButtonActive();
        
        // 只有当没有按钮激活且最后发送的速度不是0时，才发送停止命令
        // 添加额外的安全检查：确保不是程序启动时的初始状态
        if (!isAnyButtonActive && 
            (this.lastSentVelocity.vx !== 0 || this.lastSentVelocity.vy !== 0 || this.lastSentVelocity.vw !== 0) &&
            this.velocitySafetyCheckCount > 2) { // 跳过前2次检查，避免启动时误判
            
            console.log(`安全检查 #${this.velocitySafetyCheckCount}: 无按钮激活但速度非0，发送停止命令`);
            
            // 立即发送停止命令
            this.sendVelocityCommand(0, 0, 0);
            
            // 记录安全检查日志
            console.log(`安全检查 #${this.velocitySafetyCheckCount} 完成: 已发送停止命令`);
        }
    }
    
    // 停止监控
    stopVelocityMonitor() {
        if (this.monitorInterval) {
            clearInterval(this.monitorInterval);
            this.monitorInterval = null;
        }
        console.log('速度安全监控已停止');
    }

    // 检查是否有任何按钮处于激活状态
    isAnyButtonActive() {
        const forwardBtn = document.querySelector('.control-btn.forward');
        const backwardBtn = document.querySelector('.control-btn.backward');
        const leftBtn = document.querySelector('.control-btn.left');
        const rightBtn = document.querySelector('.control-btn.right');
        
        return (forwardBtn && forwardBtn.classList.contains('active')) ||
               (backwardBtn && backwardBtn.classList.contains('active')) ||
               (leftBtn && leftBtn.classList.contains('active')) ||
               (rightBtn && rightBtn.classList.contains('active'));
    }

    async sendVelocityCommand(vx, vy, vw) {
        // 记录最后发送的速度
        this.lastSentVelocity = { vx, vy, vw };
        
        try {
            const payload = JSON.stringify({ vx, vy, vw });
            console.log('发送运动命令:', payload);
            
            const response = await fetch(`${this.apiUrl}/api/control/velocity`, {
                method: 'POST',
                mode: 'cors',
                headers: {
                    'Content-Type': 'application/json',
                    'Accept': 'application/json',
                },
                body: payload
            });
            
            console.log('运动命令响应状态:', response.status, response.statusText);
            
            if (response.ok) {
                const result = await response.text();
                console.log('运动命令发送成功:', result);
                // 命令发送成功时，如果之前是未连接状态，重新检查连接
                if (!this.isConnected) {
                    setTimeout(() => this.checkConnection(), 1000);
                }
            } else {
                const errorText = await response.text();
                console.error('运动命令发送失败，状态码:', response.status, '错误:', errorText);
            }
        } catch (error) {
            console.error('发送运动命令失败:', error);
            // 不显示错误提示，避免频繁提示
        }
    }
    detectApiUrl() {
        const hostname = window.location.hostname;
        const port = 8527;
        
        // 如果是本地访问，使用localhost
        if (hostname === 'localhost' || hostname === '127.0.0.1') {
            return `http://localhost:${port}`;
        }
        
        // 如果是IP地址访问，直接使用该IP
        if (/^\d+\.\d+\.\d+\.\d+$/.test(hostname)) {
            return `http://${hostname}:${port}`;
        }
        
        // 默认使用当前主机名
        return `http://${hostname}:${port}`;
    }

    // 添加配置服务器地址的方法
    configureServerAddress() {
        const currentIp = this.apiUrl.replace('http://', '').replace(':8527', '');
        const newIp = prompt('请输入ROS服务器IP地址（当前：' + currentIp + '）:', currentIp);
        
        if (newIp && newIp.trim()) {
            const newApiUrl = `http://${newIp.trim()}:8527`;
            localStorage.setItem('ros_api_url', newApiUrl);
            this.apiUrl = newApiUrl;
            this.showMessage('服务器地址已更新，正在重新连接...', 'info');
            
            // 重新检查连接
            setTimeout(() => {
                this.checkConnection();
            }, 1000);
        }
    }
    setupEventListeners() {
        // 恢复全局触摸事件阻止，防止页面滚动
        document.addEventListener('touchmove', function(e) {
            // 仅在控制按钮区域阻止默认滚动行为
            if (e.target.closest('.control-btn')) {
                e.preventDefault();
            }
        }, { passive: false });
        
        // 禁用移动端长按菜单（仅对控制按钮）
        document.addEventListener('contextmenu', function(e) {
            if (e.target.closest('.control-btn')) {
                e.preventDefault();
                return false;
            }
        });
        
// 禁用文本选择（仅对控制按钮）
        document.addEventListener('selectstart', function(e) {
            if (e.target.closest('.control-btn')) {
                e.preventDefault();
                return false;
            }
        });
        
        // 键盘控制支持
        document.addEventListener('keydown', (e) => {
            if (this.currentPage === 'control') {
                this.handleKeyDown(e);
            }
        });
        
        document.addEventListener('keyup', (e) => {
            if (this.currentPage === 'control') {
                this.handleKeyUp(e);
            }
        });

    }
    
    setupTouchEvents() {
        // 为所有控制按钮添加统一的触摸事件监听器
        const controlButtons = document.querySelectorAll('.control-btn');
        
        controlButtons.forEach(button => {
            // 添加触摸优化样式
            button.style.touchAction = 'manipulation';
            button.style.webkitTouchCallout = 'none';
            button.style.webkitUserSelect = 'none';
            button.style.userSelect = 'none';
            
            // 获取按钮方向
            const direction = Array.from(button.classList).find(cls => 
                ['forward', 'backward', 'left', 'right'].includes(cls)
            );
            
if (direction) {
                // 添加触摸事件监听器
button.addEventListener('touchstart', (event) => {
                    this.handleTouchStart(direction, event);
                }, { passive: false });
                
                button.addEventListener('touchend', (event) => {
                    this.handleTouchEnd(direction, event);
                }, { passive: false });
                
                button.addEventListener('touchcancel', (event) => {
this.handleTouchEnd(direction, event);
                }, { passive: false });
            }
        });
    }

handleKeyDown(e) {
        if (this.currentMove) return;
        
        switch(e.key) {
case 'ArrowUp':
case 'w':
case 'W':
                e.preventDefault();
this.startMove('forward');
                break;
            case 'ArrowDown':
            case 's':
            case 'S':
                e.preventDefault();
                this.startMove('backward');
                break;
            case 'ArrowLeft':
            case 'a':
            case 'A':
                e.preventDefault();
                this.startMove('left');
                break;
            case 'ArrowRight':
            case 'd':
            case 'D':
                e.preventDefault();
                this.startMove('right');
                break;
            case ' ':
e.preventDefault();
                this.emergencyStop();
                break;
        }
    }
    
    handleKeyUp(e) {
        switch(e.key) {
            case 'ArrowUp':
            case 'w':
case 'W':
            case 'ArrowDown':
            case 's':
            case 'S':
            case 'ArrowLeft':
case 'a':
            case 'A':
            case 'ArrowRight':
            case 'd':
            case 'D':
                e.preventDefault();
                this.stopMove();
                break;
        }
    }
    
    // 恢复触摸事件处理方法，移除滚动优化
    // 优化触摸事件处理方法
    handleTouchStart(direction, event) {
        // 阻止默认行为
        event.preventDefault();
        event.stopPropagation();
        
        // 记录触摸开始时间
        this.touchStartTime = Date.now();
        
        // 如果已经有移动在进行，先停止
        if (this.currentMove) {
            this.stopMove();
        }
        
        // 开始移动
        this.startMove(direction);
        
        return false;
    }
    
    handleTouchEnd(direction, event) {
        // 阻止默认行为
        event.preventDefault();
        event.stopPropagation();
        
        // 计算触摸持续时间
        const touchDuration = Date.now() - this.touchStartTime;
        
        // 确保停止移动
        this.stopMove();
        
        // 如果是极短的触摸（小于50ms），可能是误触，额外发送一次停止命令
        if (touchDuration < 50) {
            setTimeout(() => {
                this.sendVelocityCommand(0, 0, 0);
            }, 10);
        }
        
        return false;
    }
    
    async loadPresetCommands() {
        try {
            const response = await fetch(`${this.apiUrl}/api/command/preset`);
            if (response.ok) {
                const data = await response.json();
                this.presetCommands = data.preset_commands || {};
                console.log('加载预设命令成功:', this.presetCommands);
            } else {
                throw new Error('加载预设命令失败');
            }
        } catch (error) {
            console.error('加载预设命令失败:', error);
            // 如果加载失败，使用默认的硬编码命令作为后备
            this.presetCommands = {
                'button1': {name: '启动导航', command: 'source /home/unt/code/nav2_ws/install/setup.bash;ros2 launch nav2_bringup navigation_launch.py', description: ''},
                'button2': {name: '关闭导航', command: 'killall -9 lifecycle_manager_navigation bt_navigator controler_server planner_server behavior_server smoother_server map_server velocity_smoother waypoint_follow', description: ''},
                'button3': {name: '停止运动', command: 'rosservice call /stop_motion', description: ''},
                'button4': {name: '重置定位', command: 'rosservice call /reset_localization', description: ''},
                'button5': {name: '开始建图', command: 'rosservice call /start_mapping', description: ''},
                'button6': {name: '保存地图', command: 'rosservice call /save_map', description: ''}
            };
        }
    }

    async executePreset(buttonId) {
        if (!this.isConnected) {
            this.showMessage('未连接到ROS服务器', 'error');
            return;
        }
        
        // 从服务器获取的预设命令中查找
        const presetCommand = this.presetCommands[buttonId];
        if (presetCommand && presetCommand.command) {
            document.getElementById('command-text').value = presetCommand.command;
            await this.sendCommand();
        } else {
            this.showMessage('未找到对应的预设命令', 'error');
        }
    }

    async checkConnection() {
        // 如果正在检查连接，避免重复检查
        if (this.checkingConnection) {
            return;
        }
        
        this.checkingConnection = true;
        
        try {
            console.log('正在检查连接...', this.apiUrl);
            
            // 不立即设置连接中状态，避免闪烁
            // 只有在确认连接失败时才更新状态
            
            // 使用AbortController实现超时控制
            const controller = new AbortController();
            const timeoutId = setTimeout(() => controller.abort(), 5000);
            
            const response = await fetch(`${this.apiUrl}/api/topics/list`, {
                method: 'GET',
                mode: 'cors',
                headers: {
                    'Accept': 'application/json',
                    'Content-Type': 'application/json',
                },
                credentials: 'omit',
                signal: controller.signal
});
            
            clearTimeout(timeoutId);
            
            console.log('连接响应状态:', response.status, response.statusText);
            
            if (response.ok) {
                const text = await response.text();
                console.log('原始响应内容:', text);
                
                try {
                    const data = JSON.parse(text);
                    console.log('解析后的数据:', data);
                    
                    if (data && data.topics !== undefined) {
                        this.setConnectionStatus(true, '已连接');
                        console.log('连接成功，可用话题数量:', data.topics ? data.topics.length : 0);
                    } else {
                        // 只有在连续多次失败时才更新状态
                        this.connectionFailCount = (this.connectionFailCount || 0) + 1;
                        if (this.connectionFailCount >= 3) {
                            this.setConnectionStatus(false, 'API响应格式错误');
                        }
                        console.error('API响应格式不正确，缺少topics字段:', data);
                    }
                } catch (parseError) {
                    // 只有在连续多次失败时才更新状态
                    this.connectionFailCount = (this.connectionFailCount || 0) + 1;
                    if (this.connectionFailCount >= 3) {
                        this.setConnectionStatus(false, 'JSON解析失败');
                    }
                    console.error('JSON解析失败:', parseError, '原始内容:', text);
                }
            } else {
                // 只有在连续多次失败时才更新状态
                this.connectionFailCount = (this.connectionFailCount || 0) + 1;
                if (this.connectionFailCount >= 3) {
                    this.setConnectionStatus(false, `连接失败: ${response.status}`);
                }
                console.error('连接检查失败，状态码:', response.status, '状态文本:', response.statusText);
            }
        } catch (error) {
// 只有在连续多次失败时才更新状态
            this.connectionFailCount = (this.connectionFailCount || 0) + 1;
            
            if (error.name === 'AbortError') {
                if (this.connectionFailCount >= 3) {
                    this.setConnectionStatus(false, '连接超时');
                }
                console.error('连接超时，请检查网络或服务器状态:', error);
            } else if (error.name === 'TypeError' && error.message.includes('Failed to fetch')) {
                if (this.connectionFailCount >= 3) {
                    this.setConnectionStatus(false, '网络连接失败');
                }
                console.error('网络连接失败，请检查服务器是否运行:', error);
            } else {
                if (this.connectionFailCount >= 3) {
                    this.setConnectionStatus(false, '连接异常');
                }
                console.error('连接检查异常:', error);
            }
        } finally {
            this.checkingConnection = false;
            
            // 连接成功时重置失败计数
            if (this.isConnected) {
                this.connectionFailCount = 0;
            }
        }
    }
    
    setConnectionStatus(connected, message = null) {
        // 如果连接状态没有变化，不更新显示
        if (this.isConnected === connected && this.lastConnectionMessage === message) {
            return;
        }
        
        // 添加状态变化延迟，避免频繁闪烁
        if (this.connectionStatusTimeout) {
            clearTimeout(this.connectionStatusTimeout);
        }
        
        this.connectionStatusTimeout = setTimeout(() => {
            this.isConnected = connected;
            this.lastConnectionMessage = message;
            
            const statusElement = document.getElementById('connection-status');
            if (statusElement) {
                if (connected) {
                    statusElement.textContent = '已连接';
                    statusElement.className = 'status-indicator connected';
                } else {
                    statusElement.textContent = message || '未连接';
                    statusElement.className = 'status-indicator disconnected';
                }
            }
            console.log('连接状态更新:', connected ? '已连接' : (message || '未连接'));
        }, 1000); // 延迟1秒更新，避免短暂波动
    }
    
    // 新的按钮按下处理函数
    handleButtonDown(direction, event) {
        // 阻止默认行为，防止页面滚动或选择文本
        if (event) {
            event.preventDefault();
            event.stopPropagation();
        }
        
        // 记录按下时间
        this.buttonDownTime = Date.now();
        this.lastButtonDirection = direction;
        
        // 开始移动
        this.startMove(direction);
        
        console.log(`按钮按下: ${direction}, 时间: ${this.buttonDownTime}`);
    }
    
    // 新的按钮释放处理函数
    handleButtonUp(direction, event) {
        // 阻止默认行为
        if (event) {
            event.preventDefault();
            event.stopPropagation();
        }
        
        // 计算按下持续时间
        const pressDuration = Date.now() - this.buttonDownTime;
        
        // 确保停止移动
        this.stopMove();
        
        console.log(`按钮释放: ${direction}, 持续时间: ${pressDuration}ms`);
    }
    
    async startMove(direction) {
        if (!this.isConnected) {
            this.showMessage('未连接到ROS服务器', 'error');
            return;
        }

        // 如果已经在移动，先停止之前的移动
        if (this.currentMove) {
            this.stopMove();
            // 等待一小段时间确保停止命令已处理
            await new Promise(resolve => setTimeout(resolve, 10));
        }
        
        // 设置按钮按下状态
        this.isButtonPressed = true;
        this.currentMove = direction;
        
        const linearSpeed = this.getLinearSpeed();
        const angularSpeed = this.getAngularSpeed();
        
        let vx = 0;
        let vy = 0;
        let vw = 0;
        
        switch(direction) {
            case 'forward':
                vx = linearSpeed;  // x方向正速度
                vy = 0;
                vw = 0;
                break;
            case 'backward':
                vx = -linearSpeed; // x方向负速度
                vy = 0;
                vw = 0;
                break;
            case 'left':
                vx = 0;
                vy = 0;
                vw = angularSpeed;  // 正角速度（逆时针）
                break;
            case 'right':
                vx = 0;
                vy = 0;
                vw = -angularSpeed; // 负角速度（顺时针）
                break;
        }
        
        // 添加按钮激活状态
        this.setButtonActive(direction, true);
        
        // 立即发送一次命令
        this.sendVelocityCommand(vx, vy, vw);
        
        // 持续发送命令，每100ms发送一次
        this.moveInterval = setInterval(() => {
            this.sendVelocityCommand(vx, vy, vw);
        }, 100);
        
        console.log(`开始移动: ${direction}, vx=${vx}, vy=${vy}, vw=${vw}, 按钮按下状态: ${this.isButtonPressed}`);
    }
    
    stopMove() {
        // 如果没有在移动，直接返回
        if (!this.currentMove && !this.moveInterval) {
            return;
        }
        
        console.log('开始停止移动处理');
        
        // 清除定时器
        if (this.moveInterval) {
            clearInterval(this.moveInterval);
            this.moveInterval = null;
            console.log('定时器已清除');
        }
        
        // 重置按钮按下状态
        this.isButtonPressed = false;
        
        // 移除所有按钮的激活状态
        this.setButtonActive('forward', false);
        this.setButtonActive('backward', false);
        this.setButtonActive('left', false);
        this.setButtonActive('right', false);
        
        // 发送停止命令（多重保护）
        this.sendVelocityCommand(0, 0, 0);
        // 延迟再次发送停止命令，确保命令到达
        setTimeout(() => {
            this.sendVelocityCommand(0, 0, 0);
        }, 20);
        
        // 最终确认停止
        setTimeout(() => {
            this.currentMove = null;
            console.log('移动已完全停止，按钮按下状态: ' + this.isButtonPressed);
        }, 30);
        
        console.log('停止命令已发送');
    }
    
    setButtonActive(direction, active) {
        const button = document.querySelector(`.control-btn.${direction}`);
        if (button) {
            if (active) {
                button.classList.add('active');
            } else {
                button.classList.remove('active');
            }
        }
    }
    
    getLinearSpeed() {
        const slider = document.getElementById('linear-speed');
        return (slider.value / 100) * 1.0; // 最大1.0 m/s（更安全的速度）
    }
    
    getAngularSpeed() {
        const slider = document.getElementById('angular-speed');
        return (slider.value / 100) * 1.0; // 最大1.0 rad/s
    }
    
emergencyStop() {
        this.stopMove();
        this.showMessage('紧急停止已激活', 'warning');
    }
    
    updateSpeedDisplay() {
        const linearSlider = document.getElementById('linear-speed');
        const angularSlider = document.getElementById('angular-speed');
        const linearValue = document.getElementById('linear-speed-value');
        const angularValue = document.getElementById('angular-speed-value');
        const currentLinear = document.getElementById('current-linear-speed');
        const currentAngular = document.getElementById('current-angular-speed');
        
        if (!linearSlider || !angularSlider) {
            return;
        }
        
        if (linearValue) {
            linearValue.textContent = `${linearSlider.value}%`;
        }
        if (angularValue) {
            angularValue.textContent = `${angularSlider.value}%`;
        }
        
        const linearMeters = (linearSlider.value / 100) * 1.0;
        const angularRadians = (angularSlider.value / 100) * 1.0;
        
        if (currentLinear) {
            currentLinear.textContent = linearMeters.toFixed(2);
        }
        if (currentAngular) {
            currentAngular.textContent = angularRadians.toFixed(2);
        }
    }
    
    async refreshTopics() {
        try {
            const response = await fetch(`${this.apiUrl}/api/topics/list`);
            if (response.ok) {
                const data = await response.json();
                this.updateTopicSelect(data.topics);
            }
        } catch (error) {
            console.error('刷新话题列表失败:', error);
        }
    }
    
    updateTopicSelect(topics) {
        const select = document.getElementById('topic-select');
        const currentValue = select.value;
        
        select.innerHTML = '<option value="">-- 请选择话题 --</option>';
        
        topics.forEach(topic => {
            const option = document.createElement('option');
            option.value = topic;
            option.textContent = topic;
            if (topic === currentValue) {
                option.selected = true;
            }
            select.appendChild(option);
        });
    }
    
    async selectTopic() {
        const select = document.getElementById('topic-select');
        const topic = select.value;
        if (!topic) {
            this.stopMonitoring();
            return;
        }
        
        try {
            const response = await fetch(`${this.apiUrl}/api/monitor/subscribe`, {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify({ topic })
            });
            
            if (response.ok) {
                this.startMonitoring(topic);
            } else {
                throw new Error('话题订阅失败');
            }
        } catch (error) {
            console.error('选择话题失败:', error);
            this.showMessage('话题订阅失败', 'error');
        }
    }
    
    startMonitoring(topic) {
        // 这里应该实现WebSocket连接来接收实时数据
        // 现在使用模拟数据演示
        this.simulateTopicData(topic);
    }
    
    stopMonitoring() {
        if (this.dataInterval) {
            clearInterval(this.dataInterval);
            this.dataInterval = null;
        }
        this.chartData = [];
        this.updateChart();
    }
    
    simulateTopicData(topic) {
        this.stopMonitoring();
        
        this.dataInterval = setInterval(() => {
            const value = Math.random() * 100;
            const timestamp = Date.now();
            this.chartData.push({ x: timestamp, y: value });
            
            if (this.chartData.length > this.maxDataPoints) {
                this.chartData.shift();
            }
            
            this.updateChart();
            this.updateDataDisplay(value);
        }, 100);
    }
    
    initializeChart() {
        const chartCanvas = document.getElementById('data-chart');
        if (!chartCanvas) {
            console.warn('图表画布不存在，跳过图表初始化');
            return;
        }
        if (this.chart) {
            return;
        }
        
        const ctx = chartCanvas.getContext('2d');
        this.chart = new Chart(ctx, {
            type: 'line',
            data: {
                datasets: [{
                    label: '数据值',
                    data: [],
                    borderColor: 'rgb(66, 153, 225)',
                    backgroundColor: 'rgba(66, 153, 225, 0.1)',
                    tension: 0.2,
                    pointRadius: 0,
                    fill: true,
                    parsing: false
                }]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                scales: {
                    x: {
                        type: 'linear',
                        position: 'bottom'
                    },
                    y: {
                        beginAtZero: true
                    }
                },
                animation: {
                    duration: 0
                },
                plugins: {
                    legend: {
                        labels: {
                            color: '#e2e8f0'
                        }
                    }
                }
            }
        });
    }
    
    updateChart() {
        if (this.chart) {
            this.chart.data.datasets[0].data = this.chartData;
            this.chart.update('none');
        }
    }
    
    updateDataDisplay(currentValue) {
        const currentValueEl = document.getElementById('current-value');
        const maxValueEl = document.getElementById('max-value');
        const minValueEl = document.getElementById('min-value');
        const avgValueEl = document.getElementById('avg-value');
        
        // 检查DOM元素是否存在
        if (!currentValueEl) {
            console.warn('数据监控元素不存在，跳过数据更新');
            return;
        }
        
        currentValueEl.textContent = currentValue.toFixed(2);
        
        const values = this.chartData.map(point => point.y);
        if (values.length > 0) {
            const max = Math.max(...values);
            const min = Math.min(...values);
            const avg = values.reduce((a, b) => a + b, 0) / values.length;
            
            // 检查其他元素是否存在
            if (maxValueEl) maxValueEl.textContent = max.toFixed(2);
            if (minValueEl) minValueEl.textContent = min.toFixed(2);
            if (avgValueEl) avgValueEl.textContent = avg.toFixed(2);
        }
    }
    
    async sendCommand() {
        const commandText = document.getElementById('command-text').value.trim();
        
        if (!commandText) {
            this.showMessage('请输入ROS指令', 'warning');
            return;
        }
        
        if (!this.isConnected) {
            this.showMessage('未连接到ROS服务器', 'error');
            return;
        }
        
        try {
            const response = await fetch(`${this.apiUrl}/api/command/send`, {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify({ command: commandText })
            });
            
            if (response.ok) {
                const result = await response.json();
                this.showMessage('指令发送成功', 'success');
                document.getElementById('command-text').value = '';
                this.loadCommandHistory();
            } else {
                throw new Error('指令发送失败');
            }
        } catch (error) {
            console.error('发送指令失败:', error);
            this.showMessage('指令发送失败', 'error');
        }
    }
    
    async loadCommandHistory() {
        try {
            const response = await fetch(`${this.apiUrl}/api/command/history`);
            if (response.ok) {
                const data = await response.json();
                this.displayCommandHistory(data.history);
            }
        } catch (error) {
            console.error('加载命令历史失败:', error);
        }
    }
    
    displayCommandHistory(history) {
        const historyList = document.getElementById('history-list');
        historyList.innerHTML = '';
        
        history.reverse().forEach(item => {
            const historyItem = document.createElement('div');
            historyItem.className = `history-item ${item.success ? 'success' : 'error'}`;
            historyItem.innerHTML = `
                <div class="history-command">${this.escapeHtml(item.command)}</div>
                <div class="history-result">${this.escapeHtml(item.result)}</div>
                <div class="history-time">${new Date(item.timestamp * 1000).toLocaleString()}</div>
            `;
            
            historyItem.addEventListener('click', () => {
                document.getElementById('command-text').value = item.command;
            });
            
            historyList.appendChild(historyItem);
        });
    }
    
    async executePreset(buttonId) {
        try {
            const response = await fetch('/api/command/execute_preset', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify({ button_id: buttonId })
            });
            
            const result = await response.json();
            
            if (result.status === 'success') {
                // 重新加载命令历史以显示最新的执行结果
                this.loadCommandHistory();
                this.showMessage(`预设命令 ${buttonId} 执行成功`, 'success');
            } else {
                this.showMessage(`预设命令 ${buttonId} 执行失败: ${result.message}`, 'error');
            }
        } catch (error) {
            console.error('执行预设命令失败:', error);
            this.showMessage(`执行预设命令失败: ${error.message}`, 'error');
        }
    }
    
    showPage(pageName, triggerElement = null) {
        // 隐藏所有页面
        document.querySelectorAll('.page').forEach(page => {
            page.classList.remove('active');
        });
        
        // 显示指定页面
        const targetPage = document.getElementById(`${pageName}-page`);
        if (targetPage) {
            targetPage.classList.add('active');
        }
        
        // 更新导航按钮状态
        document.querySelectorAll('.nav-btn').forEach(btn => {
            btn.classList.remove('active');
        });

        if (!triggerElement) {
            triggerElement = document.querySelector(`.nav-btn[onclick="showPage('${pageName}')"]`);
        }
        if (triggerElement) {
            triggerElement.classList.add('active');
        }
        
        this.currentPage = pageName;
        
        // 页面切换时的特殊处理
        if (pageName === 'monitor') {
            this.initializeChart();
            this.updateChart();
            this.refreshTopics();
            requestAnimationFrame(() => {
                if (this.chart) {
                    this.chart.resize();
                }
            });
        } else {
            this.stopMonitoring();
            if (pageName === 'command') {
                this.loadCommandHistory();
            }
        }

        // 页面切换后收起移动端菜单
        const navMenu = document.getElementById('nav-menu');
        const hamburgerBtn = document.querySelector('.hamburger-btn');
        if (navMenu && hamburgerBtn) {
            navMenu.classList.remove('active');
            hamburgerBtn.classList.remove('active');
        }
    }
    
    showMessage(message, type = 'info') {
        // 创建消息元素
        const messageEl = document.createElement('div');
        messageEl.className = `message message-${type}`;
        messageEl.textContent = message;
        
        // 添加样式
        messageEl.style.cssText = `
            position: fixed;
            top: 20px;
            right: 20px;
            padding: 15px 20px;
            border-radius: 8px;
            color: white;
            font-weight: 500;
            z-index: 1000;
            transform: translateX(100%);
            transition: transform 0.3s ease;
        `;
        
        // 根据类型设置颜色
        const colors = {
            info: '#4299e1',
            success: '#10b981',
            warning: '#f59e0b',
            error: '#ef4444'
        };
        messageEl.style.backgroundColor = colors[type] || colors.info;
        
        document.body.appendChild(messageEl);
        // 显示动画
        setTimeout(() => {
            messageEl.style.transform = 'translateX(0)';
        }, 100);
        // 自动隐藏
        setTimeout(() => {
            messageEl.style.transform = 'translateX(100%)';
            setTimeout(() => {
                document.body.removeChild(messageEl);
            }, 300);
        }, 3000);
    }
    
    escapeHtml(text) {
        const div = document.createElement('div');
        div.textContent = text;
        return div.innerHTML;
    }
}

// 全局函数
function showPage(pageName) {
    const triggerElement = this instanceof HTMLElement ? this : null;
    window.controller.showPage(pageName, triggerElement);
}

function startMove(direction) {
    window.controller.startMove(direction);
}

function stopMove() {
    window.controller.stopMove();
}

function emergencyStop() {
    window.controller.emergencyStop();
}

function updateSpeedDisplay() {
    window.controller.updateSpeedDisplay();
}

function refreshTopics() {
    window.controller.refreshTopics();
}

function selectTopic() {
    window.controller.selectTopic();
}

function sendCommand() {
    window.controller.sendCommand();
}

function executePreset(buttonId) {
    window.controller.executePreset(buttonId);
}

// 初始化应用
document.addEventListener('DOMContentLoaded', () => {
    window.controller = new ROSWebController();
});

// 添加汉堡菜单切换功能
function toggleMenu() {
    const navMenu = document.getElementById('nav-menu');
    const hamburgerBtn = document.querySelector('.hamburger-btn');
    
    navMenu.classList.toggle('active');
    hamburgerBtn.classList.toggle('active');
}

// 点击页面其他区域关闭菜单
document.addEventListener('click', function(e) {
    const navMenu = document.getElementById('nav-menu');
    const hamburgerBtn = document.querySelector('.hamburger-btn');
    
    if (!navMenu.contains(e.target) && !hamburgerBtn.contains(e.target)) {
        navMenu.classList.remove('active');
        hamburgerBtn.classList.remove('active');
    }
});