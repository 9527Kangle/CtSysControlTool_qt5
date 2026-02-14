import struct



# split_file = r"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split2"

_path = r'/home/li/data/2026-02-14-18-36-10-242'

split_files = (
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split1",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split2",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split3",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split4",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split5",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split6",
)

float_list = []
item_size = 2 # uint16_t

dataList = [ open(sf, 'rb').read() for sf in split_files ]

_len_bef = 0
for d in dataList:
    if _len_bef != 0 and len(d) != _len_bef:
        print("长度不想等!")
        exit()
    
# '<' 表示小端序, 'f' 表示 float, 'H' 表示unsigned short, 'count' 表示重复次数
float_list = [ list(struct.unpack(f'<{len(d) // item_size}H', d)) for d in dataList ]

# print(float_list[0][:100])

# for fl in float_list:
val = None
for i in range(0, len(float_list[0])):
    # val = None
    for x in range(0, len(float_list)):
        cur = float_list[x][i]
        if val is None:
            val = cur
            # print(f"--[{x}][{i}] {val} {cur}")
            continue
        # print(f"[{x}][{i}] {val} {cur}")
        # val += 1
        val2 = val + x
        val2 %= 65536
        # if val2 == 65536:
        #     val2 = 0
        if val2 != cur:
            print(f"[{x}][{i}] {val2} != {cur}")
            exit()
    val += 1
    val2 %= 65536

# for sf in split_files:

#     with open(sf, 'rb') as f:
#         data = f.read()
#         count = len(data) // item_size
#         # '<' 表示小端序, 'f' 表示 float, 'H' 表示unsigned short, 'count' 表示重复次数
#         float_list = list(struct.unpack(f'<{count}H', data))
#         print(float_list[:100])
#         # _item = 65534
#         # for item in float_list:
#         #     if _item != 65534 and (item - _item) != 1:
#         #         print(f'{sf} {item} {_item}')
#         #     _item = item
#         # print(float_list[:1000])
#         ...
#     break

