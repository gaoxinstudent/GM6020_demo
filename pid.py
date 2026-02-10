import can
import struct
import sys
import time
import threading
import math

def init_can(channel='can0', bitrate=1000000):
    """初始化 CAN 总线"""
    try:
        bus = can.interface.Bus(channel=channel, bustype='socketcan', bitrate=bitrate)
        print(f"✅ CAN 接口 {channel} 初始化成功")
        return bus
    except OSError:
        print(f"❌ 错误: 无法打开 CAN 接口 {channel}")
        print("请检查 USB-CAN 模块是否连接，并确认已执行 sudo ip link set can0 up")
        sys.exit(1)

# 全局变量，用于存储电机反馈状态
# map: motor_id -> {'angle': 0, 'speed': 0, 'current': 0, 'temp': 0, 'total_angle': 0, 'offset_angle': -1}
motor_states = {}
states_lock = threading.Lock()

class ReceiveThread(threading.Thread):
    def __init__(self, bus):
        super().__init__()
        self.bus = bus
        self.running = True
        self.daemon = True # 设置为守护线程，主程序退出时自动结束

    def run(self):
        while self.running:
            try:
                msg = self.bus.recv(timeout=0.1)
                if msg:
                    self.parse_message(msg)
            except Exception as e:
                # print(f"CAN 接收错误: {e}")
                pass
    
    def parse_message(self, msg):
        # GM6020 反馈 ID: 
        # ID 1-4: 0x205 - 0x208
        # ID 5-7: 0x209 - 0x20B
        motor_id = -1
        if 0x205 <= msg.arbitration_id <= 0x208:
            motor_id = msg.arbitration_id - 0x204
        elif 0x209 <= msg.arbitration_id <= 0x20B:
            motor_id = msg.arbitration_id - 0x204 # ID 5 is 0x209. 0x209 - 0x204 = 5. Correct.
        
        if motor_id != -1 and len(msg.data) == 8:
            # 解析数据: angel (0-1), speed (2-3), current (4-5), temp (6)
            # Big-Endian
            raw_angle = (msg.data[0] << 8) | msg.data[1]
            raw_speed = (msg.data[2] << 8) | msg.data[3] # RPM
            raw_current = (msg.data[4] << 8) | msg.data[5]
            temp = msg.data[6]
            
            with states_lock:
                if motor_id not in motor_states:
                    motor_states[motor_id] = {
                        'angle': raw_angle, 
                        'speed': raw_speed, 
                        'current': raw_current, 
                        'temp': temp,
                        'total_angle': raw_angle, # 初始值为当前角度
                        'offset_angle': raw_angle
                    }
                else:
                    state = motor_states[motor_id]
                    last_angle = state['angle']
                    
                    # 多圈角度累积逻辑
                    diff = raw_angle - last_angle
                    if diff > 4096:
                        diff -= 8192
                    elif diff < -4096:
                        diff += 8192
                    
                    state['total_angle'] += diff
                    state['angle'] = raw_angle
                    state['speed'] = raw_speed
                    state['current'] = raw_current
                    state['temp'] = temp

class PIDController:
    def __init__(self, kp, ki, kd, max_out=16384, max_i=5000):
        self.kp = kp
        self.ki = ki
        self.kd = kd
        self.max_out = max_out
        self.max_i = max_i
        self.err_sum = 0
        self.last_err = 0
    
    def update(self, target, feedback):
        err = target - feedback
        self.err_sum += err
        
        # 积分限幅
        if self.err_sum > self.max_i: self.err_sum = self.max_i
        if self.err_sum < -self.max_i: self.err_sum = -self.max_i
        
        d_err = err - self.last_err
        
        output = self.kp * err + self.ki * self.err_sum + self.kd * d_err
        self.last_err = err
        
        # 输出限幅
        if output > self.max_out: output = self.max_out
        if output < -self.max_out: output = -self.max_out
        
        return int(output)

def get_valid_input(prompt, min_val, max_val, input_type=int):
    """通用的输入获取函数，包含范围检查"""
    while True:
        try:
            user_input = input(prompt)
            if user_input.lower() == 'q':
                return 'q'
            
            value = input_type(user_input)
            if min_val <= value <= max_val:
                return value
            else:
                print(f"⚠️ 输入超出范围，请输入 {min_val} 到 {max_val} 之间的数值。")
        except ValueError:
            print("⚠️ 输入格式错误，请输入数字。")

def send_motor_command(bus, motor_id, mode, value):
    """
    根据协议文档发送 CAN 指令
    """
    # 1. 确定 CAN ID 和 限制范围
    
    # 电流模式 (Mode 2)
    if mode == 2:
        if 1 <= motor_id <= 4:
            arbitration_id = 0x1FE
        else:
            arbitration_id = 0x2FE
        
        # 电流范围 -16384 ~ 16384
        limit = 16384
        val_name = "电流值"

    # 位置闭环 (软件 PID)
    # 本次请求发送的是“电流指令”，但由 PID 计算得出
    # 这里不需要特殊的 arbitration_id 逻辑，因为我们实际上是在发电流控制包
    # 此函数如果被直接调用（非 main 循环中），mode=3 可能不应该发包，或者解释为发包
    # 但为了兼容 main 循环的调用结构，我们保留这里的 check
    

    
    else:
        print("❌ 未知模式")
        return


    
    # 2. 数值限幅
    if value > limit: value = limit
    if value < -limit: value = -limit

    # 3. 构建 8 字节数据包
    # 协议要求：高8位在前，低8位在后 (Big-Endian >h)
    # 定位该电机在 8 字节中的位置：
    # ID 1/5 -> index 0, ID 2/6 -> index 2, ID 3/7 -> index 4, ID 4 -> index 6
    data_index = ((motor_id - 1) % 4) * 2
    
    payload = bytearray(8)
    struct.pack_into('>h', payload, data_index, value) # 将数值填入对应位置
    
    # 4. 发送消息
    msg = can.Message(arbitration_id=arbitration_id, data=payload, is_extended_id=False)
    
    try:
        bus.send(msg)
        print("-" * 40)
        print(f"🚀 发送成功 -> ID: {motor_id} | 模式: {val_name} | 发送值: {value}")
        print(f"🔍 调试详情: CAN_ID=0x{arbitration_id:X}  Data={payload}")
        print("-" * 40)
    except can.CanError as e:
        print(f"❌ 发送失败: {e}")

def main():
    print("=" * 50)
    print("   RoboMaster GM6020 交互式控制工具")
    print("   输入 'q' 随时退出")
    print("=" * 50)

    bus = init_can()
    
    # 启动接收线程
    recv_thread = ReceiveThread(bus)
    recv_thread.start()

    while True:
        print("\n--- 新的指令 ---")
        
        # 步骤 1: 输入 ID
        motor_id = get_valid_input("1. 请输入电机 ID (1-7): ", 1, 7)
        if motor_id == 'q': break

        # 步骤 2: 输入模式
        print("2. 请选择控制模式:")
        print("   [2] 电流模式 (范围 ±16384)")
        print("   [3] 位置闭环 (软件PID, 范围 ±1000000) *使用电流环驱动")
        mode = get_valid_input("   请输入模式编号 (2 或 3): ", 2, 3)
        if mode == 'q': break

        # 步骤 3: 输入数值
        if mode == 2:
            limit = 16384
            prompt = f"3. 请输入电流数值 (-{limit} 到 {limit}): "
        else:
            limit = 1000000 # 可以是很大的多圈值
            prompt = f"3. 请输入目标位置 (Raw 0-8191/circle): "
        
        value = get_valid_input(prompt, -limit, limit)
        if value == 'q': break

        # 执行逻辑
        if mode == 2:
             # 电流模式 -> 选择发送方式
            print("4. 选择发送模式:")
            print("   [1] 单次发送")
            print("   [2] 连续发送 (按 Ctrl+C 停止, 频率 100Hz)") 
            freq_mode = get_valid_input("   请输入模式 (1 或 2): ", 1, 2)
            if freq_mode == 'q': break
            
            if freq_mode == 1:
                send_motor_command(bus, motor_id, 2, value)
            else:
                print(f"🔄 开始连续发送电流... (目标值: {value})")
                print("🛑 按 Ctrl+C 停止")
                try:
                    while True:
                        send_motor_command(bus, motor_id, 2, value)
                        time.sleep(0.01)
                except KeyboardInterrupt:
                    print("\n🛑 已停止发送")
        
        elif mode == 3:
            # 位置闭环 -> 必须连续发送与读取
            print(f"🔄 开始位置闭环控制... (目标位置: {value})")
            print("🛑 按 Ctrl+C 停止")
            
            # 简单的 PID 参数 (需要根据负载调整)
            pid = PIDController(kp=5.0, ki=0.0, kd=10.0, max_out=10000)
            
            try:
                while True:
                    # 1. 获取反馈
                    current_pos = 0
                    with states_lock:
                        if motor_id in motor_states:
                            current_pos = motor_states[motor_id]['total_angle']
                        else:
                            # 还没收到反馈，暂时不动
                            pass
                    
                    # 2. 计算 PID
                    out_current = pid.update(value, current_pos)
                    
                    # 3. 发送电流指令 (Mode 2)
                    send_motor_command(bus, motor_id, 2, out_current)
                    
                    time.sleep(0.01) # 100Hz
            except KeyboardInterrupt:
                print("\n🛑 已停止控制")
                # 发送 0 电流停机
                send_motor_command(bus, motor_id, 2, 0)
    
    recv_thread.running = False
    print("\n程序已退出，并在退出前发送了停止指令（建议手动断电）。")

if __name__ == "__main__":
    main()