import serialDev as sd
import netDev as nd
import time, re

sd_poe = None
sd_eca = None

# 测量距离
    # 用户只需要输入待测光纤大致长度，根据输入数值计算需要进行多少组测控循环
# 空间精度 & 折射率
    # 影响解调时的参数，预设几种空间精度数值供选择
# 光源光功率
# 测量模式
    # 分为采集模式和解调模式，
    # 采集模式只进行数据采集，
    # 解调模式在每次循环测量完成后进行解调，并在左侧框内显示测量图像

# 光测编码器
    # 由6个光开关与6组光纤换组成，
    # 有64种长度情况，
    # 根据待测光纤长度不同来切换64种预设光程长度。
    # 读取当前长度值、切换状态是否成功反馈

# 电控衰减器
    # 能根据预留相应指令下发，并且反馈是否响应和当前衰减值即可
    # 根据待测光纤长度不同来切换64种预设光程长度。
    # 读取当前长度值、切换状态是否成功反馈

# 电控衰减器
    # 能根据预留相应指令下发，并且反馈是否响应和当前衰减值即可

# m : re.Match[str] | None = None
m = None

def _match(pattern: str, s: str) -> bool:
    global m
    m = re.match(pattern, s)
    return True if not m is None else False

_osw_sw = ''
_poe_baud = 9


def _removeprefix(s: str, prefix: str) -> str:
    if s.startswith(prefix):
        result = s[len(prefix):]
    else:
        result = s
    return result

def onRcvPOE(cmd: str):
    global _osw_sw, _poe_baud

    s = cmd
    # 查询信息
    if s == 'INFO_?':
        sd_poe.sendCmd(f'OSW_VER1.00_SN01234567890_C08.04.00051')
    # 查询baud
    elif s == 'BAUD_?':
        sd_poe.sendCmd(f'BAUD_{_poe_baud}')
    # 设置baud
    elif s.startswith('BAUD_'):
        _poe_baud = int(_removeprefix(s, 'BAUD_'))
        sd_poe.sendCmd(f'BAUD_{_poe_baud}_OK')
    # 设置六个通道
    elif s.startswith('OSW_SW_'):
        sd_poe.sendCmd(f'{s}_OK')
        # 记录设置
        _osw_sw = _removeprefix(s, 'OSW_SW_')
    # 查询通道
    elif s == "OSW_A_?":
        sd_poe.sendCmd(f'OSW_A_{_osw_sw}')
    # 保存配置
    elif s == "SAVE_ALL":
        sd_poe.sendCmd(f'SAVE_ALL_OK')
    else:
        print(f'不支持的cmd:{cmd}')


_eca_baud = 9
_att = [0] * 6
_w = [0] * 6
_lok = [0] * 6
def onRcvECA(cmd: str) -> str:
    global _eca_baud
    
    s = cmd
    
    # match cmd:
        # 查询信息
    if s == 'INFO_?':
        sd_eca.sendCmd(f'MEMS-VOA-SM_VER1.00_SN01234567890_C08.04.00051')
    # 查询baud
    elif s == 'BAUD_?':
        sd_eca.sendCmd(f'BAUD_{_eca_baud}')
    # 设置baud
    elif s == s.startswith('BAUD_'):
        
        _eca_baud = _removeprefix(s, 'BAUD_')
        sd_eca.sendCmd(f'BAUD_{_eca_baud}_OK')
    # 设置衰减量
    elif _match(r"^VOA_([^_]+)_ATT_([^_]+)$", s):
        ch = int(m.group(1))
        _att[ch] = float(m.group(2))
        print(f'ATT: {_att}')
        sd_eca.sendCmd(f'{s}_OK')
        ...
    # 设置工作波长
    elif _match(r"^VOA_([^_]+)_W_([^_]+)$", s):
        ch = int(m.group(1))
        _w[ch] = int(m.group(2))
        print(f'W: {_w}')
        sd_eca.sendCmd(f'{s}_OK')
        ...
    # 查询工作波长\衰减量\输出功率
    elif _match(r"^VOA_([^_]+)_A_?$", s):
        ch = int(m.group(1))
        sd_eca.sendCmd(f'VOA_{m.group(1)}_{_w[ch]}_{_att[ch]}_{_lok[ch]}')
        ...
    # 设置锁定输出功率
    elif _match(r"^VOA_([^_]+)_LOK_([^_]+)$", s):
        ch = int(m.group(1))
        _lok[ch] = float(m.group(2))
        print(f'LOK: {_lok}')

# m : re.Match[str] | None = None
m = None

def _match(pattern: str, s: str) -> bool:
    global m
    m = re.match(pattern, s)
    return True if not m is None else False

_osw_sw = ''
_poe_baud = 9




def onRcvPOE(cmd: str):
    global _osw_sw, _poe_baud

    s = cmd
    # 查询信息
    if s == 'INFO_?':
        sd_poe.sendCmd(f'OSW_VER1.00_SN01234567890_C08.04.00051')
    # 查询baud
    elif s == 'BAUD_?':
        sd_poe.sendCmd(f'BAUD_{_poe_baud}')
    # 设置baud
    elif s.startswith('BAUD_'):
        _poe_baud = int(_removeprefix(s, 'BAUD_'))
        sd_poe.sendCmd(f'BAUD_{_poe_baud}_OK')
    # 设置六个通道
    elif s.startswith('OSW_SW_'):
        sd_poe.sendCmd(f'{s}_OK')
        # 记录设置
        _osw_sw = _removeprefix(s, 'OSW_SW_')
    # 查询通道
    elif s == "OSW_A_?":
        sd_poe.sendCmd(f'OSW_A_{_osw_sw}')
    # 保存配置
    elif s == "SAVE_ALL":
        sd_poe.sendCmd(f'SAVE_ALL_OK')
    else:
        print(f'不支持的cmd:{cmd}')


_eca_baud = 9
_att = [0] * 6
_w = [0] * 6
_lok = [0] * 6
def onRcvECA(cmd: str) -> str:
    global _eca_baud
    
    s = cmd
    
    # match cmd:
        # 查询信息
    if s == 'INFO_?':
        sd_eca.sendCmd(f'MEMS-VOA-SM_VER1.00_SN01234567890_C08.04.00051')
    # 查询baud
    elif s == 'BAUD_?':
        sd_eca.sendCmd(f'BAUD_{_eca_baud}')
    # 设置baud
    elif s.startswith('BAUD_'):
        _eca_baud = int(_removeprefix(s, 'BAUD_'))
        sd_eca.sendCmd(f'BAUD_{_eca_baud}_OK')
    # 设置衰减量<VOA_01_ATT_00.00>
    elif _match(r"^VOA_([^_]+)_ATT_([^_]+)$", s):
        ch = int(m.group(1))
        _att[ch] = float(m.group(2))
        print(f'ATT: {_att}')
        sd_eca.sendCmd(f'{s}_OK')
        ...
    # 设置工作波长
    elif _match(r"^VOA_([^_]+)_W_([^_]+)$", s):
        ch = int(m.group(1))
        _w[ch] = int(m.group(2))
        print(f'W: {_w}')
        sd_eca.sendCmd(f'{s}_OK')
        ...
    # 查询工作波长\衰减量\输出功率
    elif _match(r"^VOA_([^_]+)_A_?$", s):
        ch = int(m.group(1))
        sd_eca.sendCmd(f'VOA_{m.group(1)}_{_w[ch]}_{_att[ch]}_{_lok[ch]}')
        ...
    # 设置锁定输出功率
    elif _match(r"^VOA_([^_]+)_LOK_([^_]+)$", s):
        ch = int(m.group(1))
        _lok[ch] = float(m.group(2))
        print(f'LOK: {_lok}')
        sd_eca.sendCmd(f'{s}_OK')
        ...

    # 设置锁定功能关闭与查询
    elif _match(r"^VOA_([^_]+)_ULOK_([^_]+)$", s):
        # ch = int(m.group(1))
        # _lok[ch] = str(m.group(2))
        # print(f'LOK: {_lok}')
        sd_eca.sendCmd(f'{s}_OK')
        ...
    # 保存配置
    elif s == "SAVE_ALL":
        sd_eca.sendCmd(f'SAVE_ALL_OK')
    else:
        print(f'不支持的cmd:{cmd}')

_wav_swe_star = 0.
_wav_swe_stop = 0.
_wav_swe_spe = 0.
_wav_swe = 0
_pow_stat = 0
def onRcvTLS(cmd: str):
    global _wav_swe_star, _wav_swe_stop, _wav_swe_spe, _pow_stat, _wav_swe
    resp = ''
    print(f'---onRcvTLS: {cmd}')
    s = cmd

    # <厂家>, <型号>, <序列号>, <固件版本>
    if s.startswith("*IDN?"):
        resp = f'Rigol Technologies,DP832,DP8A222800012,01.14'
    # OPC
    elif s.startswith("*OPC?"):
        time.sleep(1)
        resp = f'1'
        # 起始波长
    elif _match(r"^:WAV:SWE:STAR (-?\d+\.?\d*)", s):
        _wav_swe_star = float(m.group(1))
        resp = None
    # 终止波长
    elif _match(r"^:WAV:SWE:STOP (-?\d+\.?\d*)", s):
        _wav_swe_stop = float(m.group(1))
        resp = None
    # 扫描速度
    elif _match(r"^:WAV:SWE:SPE (-?\d+\.?\d*)", s):
        _wav_swe_spe = float(m.group(1))
        resp = None
    # Start
    elif _match(r"^:POW:STAT (\d+)", s):
        _pow_stat = int(m.group(1))
        resp = None
    # SWE
    elif _match(r"^:WAV:SWE (\d+)", s):
        _wav_swe = int(m.group(1))
        resp = None
    # 查:起始波长
    elif _match(r":WAV:SWE:STAR?", s):
        resp = f'{_wav_swe_star}'
    # 查:终止波长
    elif _match(r":WAV:SWE:STOP?", s):
        resp = f'{_wav_swe_stop}'
    # 查:扫描速度
    elif _match(r":WAV:SWE:SPE?", s):
        resp = f'{_wav_swe_spe}'
    # 查:
    elif _match(r":WAV:SWE?", s):
        resp = f'{_wav_swe}'
    # 查:扫描速度
    elif _match(r":POW:STAT?", s):
        resp = f'{_pow_stat}'
    else:
        print(f'不支持的cmd:{cmd}')
    return resp

def newConn():
    global _pow_stat
    _pow_stat = 1
    ...

# def onRcvDAC(cmd: str) -> str:
#     resp = ''
#     match cmd:
#         # <厂家>, <型号>, <序列号>, <固件版本>
#         elif s.startswith("*IDN?"):
#             resp = f'Rigol Technologies,DP832,DP8A222800012,01.14'
#         case _:
#             print(f'不支持的cmd:{cmd}')
#     return resp

if __name__ == '__main__':

    try:
        sd_poe = sd.SerialDev("/dev/ttyV1", 115200, onRcvPOE)
        sd_eca = sd.SerialDev("/dev/ttyV3", 115200, onRcvECA)
        nd_tls = nd.NetDev(5001, onRcvTLS, newConn)
        # nd_dac = nd.NetDev(9002, onRcvDAC)
        while True: time.sleep(1)
    except:
        ...

