
from matplotlib import pyplot as plt
import sys

# 保存采样数据的输入文件
with open(sys.argv[1]) as f:
    # 数据
    data = list(map(float, f))

plt.plot(data)
plt.show()