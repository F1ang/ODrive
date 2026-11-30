
import numpy as np
import matplotlib.pyplot as plt

# ---------------------------------- 频谱分析波形图 --------------------------------- #

# 编码器每转计数
encoder_cpr = 2400
# 定子槽数
stator_slots = 12
# 电机极对数
pole_pairs = 7

# 一圈测量序列的样本数
N = data.size
# 傅里叶变换
fft = np.fft.rfft(data)
# 每转对应的空间谐波频率
freq = np.fft.rfftfreq(N, d=1./encoder_cpr)

# 谐波
harmonics = [0]
# 当前迭代的索引
harmonics += [(i+1)*stator_slots for i in range(pole_pairs)]
harmonics += [pole_pairs]
harmonics += [(i+1)*2*pole_pairs for i in range(int(stator_slots/4))]


# 仅保留指定谐波的频谱
fft_sparse = fft.copy()
# 傅里叶频点的索引数组
indicies = np.arange(fft_sparse.size)
# 标记需要从频谱中清零的频点
mask = [i not in harmonics for i in indicies]
fft_sparse[mask] = 0.0
# 由选中谐波重建的齿槽转矩序列
interp_data = np.fft.irfft(fft_sparse)

#%%

#plt.figure()
plt.subplot(3, 1, 1)
plt.plot(data, label='raw')
plt.plot(interp_data, label='selected harmonics IFFT')
plt.title('cogging map')
plt.xlabel('counts')
plt.ylabel('A')
plt.legend(loc='best')

#plt.figure()
plt.subplot(3, 1, 2)
plt.stem(freq, np.abs(fft)/N, label='raw')
plt.stem(freq[harmonics], np.abs(fft_sparse[harmonics])/N, markerfmt='ro', label='selected harmonics')
plt.title('cogging map spectrum')
plt.xlabel('cycles/turn')
plt.ylabel('A')
plt.legend(loc='best')

#plt.figure()
plt.subplot(3, 1, 3)
plt.stem(freq, np.abs(fft)/N, label='raw')
plt.stem(freq[harmonics], np.abs(fft_sparse[harmonics])/N, markerfmt='ro', label='selected harmonics')
plt.title('cogging map spectrum')
plt.xlabel('cycles/turn')
plt.ylabel('A')
plt.legend(loc='best')