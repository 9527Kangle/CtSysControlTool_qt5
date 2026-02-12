import struct



# split_file = r"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split2"

_path = r'/root/data/2026-02-12-17-44-59-888'

split_files = (
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split1",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split2",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split3",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split4",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split5",
    f"{_path}/1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat.split6"
)

float_list = []
item_size = 2 # uint16_t

for sf in split_files:

    with open(sf, 'rb') as f:
        data = f.read()
        count = len(data) // item_size
        # '<' 表示小端序, 'f' 表示 float, 'H' 表示unsigned short, 'count' 表示重复次数
        float_list = list(struct.unpack(f'<{count}H', data))
        _item = 65534
        for item in float_list:
            if _item != 65534 and (item - _item) != 1:
                print(f'{sf} {item} {_item}')
            _item = item
        # print(float_list[:1000])
        ...


