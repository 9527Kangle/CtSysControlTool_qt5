import serial
import time
import threading
from typing import Callable

class SerialDev(object):

    def __init__(self, port_name: str, baud_rate: int, onDataReceived: Callable[[str], None]):
        self.stop_evt = threading.Event()
        self.ser = None
        self.onDataReceived = onDataReceived
        try:
            self.ser = serial.Serial(port_name, baud_rate, timeout=1)
            if not self.ser.is_open:
                self.ser = None
                return
        except serial.SerialException as e:
            print(f"{e}")
            raise e
            # return 
        self.buffer = bytearray()
        self.thr = threading.Thread(target=self.threadRx)
        self.thr.start()

    def __del__(self):
        try:
            if hasattr(self, 'stop_evt'):
                self.stop_evt.set()
                self.thr.join() if self.thr.is_alive() else ...
        except:
            ...
        ...

    def __enter__(self):
        return self
    
    def __exit__(self, exc_type, exc_val, exc_tb):
        self.__del__() # 直接调用析构逻辑

    def sendCmd(self, cmd: str):
        _cmd = f'<{cmd}>'
        print(f"Serial Send: {_cmd}")
        self.ser.write(_cmd.encode('utf-8'))

    def parser(self, cell: bytes):
        """
        处理逻辑：
        1. 将新数据存入 buffer
        2. 循环寻找 < 和 >
        3. 提取内容并从 buffer 中删除已处理部分
        """
        self.buffer.extend(cell)

        while True:
            # 寻找起始标志 '<'
            start_idx = self.buffer.find(b'<')
            if start_idx == -1:
                # 如果没有起始标志，说明缓冲区里的数据都是无效的（或者是还没开始的）
                # 理论上可以清空，但为了安全保留最后一部分防止 < 刚好被截断
                # 这里我们选择清空非 '<' 开头的数据
                # self.buffer.clear() # 谨慎使用
                break
            
            # 寻找结束标志 '>'，从 start_idx 之后开始找
            end_idx = self.buffer.find(b'>', start_idx)
            
            if end_idx != -1:
                # 提取 < 和 > 之间的内容
                content = self.buffer[start_idx + 1 : end_idx]
                try:
                    # 将字节转换为字符串进行业务逻辑处理
                    result = content.decode('utf-8')
                    # self.on_data_received(result)
                    self.onDataReceived(result)
                except UnicodeDecodeError:
                    print(f"解码失败: {content}")

                # 处理完毕，从缓冲区中删除掉直到 '>' 的所有内容
                del self.buffer[:end_idx + 1]
                # 继续循环，检查 buffer 中是否还有后续完整的包
            else:
                # 找到了 < 但没找到 >，说明数据包还没传完，跳出循环等待下一次数据
                # 同时删除 start_idx 之前的废弃数据（如果有的话）
                if start_idx > 0:
                    del self.buffer[:start_idx]
                break
        ...

    

    def threadRx(self):
        print(f"Serial Server starting...")
        while not self.stop_evt.is_set():
            if self.ser.in_waiting > 0:
                data = self.ser.read_all()
                if not data is None:
                    self.parser(data)
            else:
                time.sleep(0.1)



if __name__ == '__main__':

    with SerialDev('COM2', 115200, lambda text: print(f"解析成功: {text}")) as dev:
        time.sleep(3)
    ...