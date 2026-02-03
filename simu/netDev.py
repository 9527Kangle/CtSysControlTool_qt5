import socket
# import time
import threading
from typing import Callable

class NetDev(object):

    def __init__(self, port: int, onDataReceived: Callable[[str], None], newConn: Callable[[str], None],):
        self.stop_evt = threading.Event()
        self.onDataReceived = onDataReceived
        self.newConn = newConn
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM) # TCP
        print("--- 1")
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1) # 地址可复用
        print("--- 2")
        self.socket.bind(('127.0.0.1', port))
        print("--- 3")
        self.socket.listen(5)
        self.thr = threading.Thread(target=self.threadRx)
        self.thr.start()
        pass

    def __del__(self):
        self.socket.close()
        ...

    def threadRx(self):
        print(f"Tcp Server starting...")
        _new = True
        while True:
            if _new:
                cli_socket, addr = self.socket.accept()
                print(f"新连接: {addr}")
                _new = False
                if self.newConn:
                    self.newConn()
            try:
                data = cli_socket.recv(1024).decode('utf-8')
                if not data:
                    print(f"连接关闭")
                    cli_socket.close()
                    _new = True
                    continue
                print(f"<<<Tcp RX: {data} .")
                data_resp = self.onDataReceived(data) if self.onDataReceived else ''
                print(f">>>Tcp Rsp: {data_resp} .")
                cli_socket.send(data_resp.encode('utf-8')) if not data_resp is None else ...
                ...
            except Exception as e:
                print(f"连接异常:{e}")
                cli_socket.close()
                _new = True
                continue
            finally:
                # cli_socket.close()
                ...
            ...
        ...

    ...
