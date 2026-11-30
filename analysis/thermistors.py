#%%
from odrive.utils import calculate_thermistor_coeffs

# 负载电阻
Rload = 3300 # 2000 for ODrive v4
# 热敏电阻在25摄氏度时的阻值
R_25 = 10000
# 热敏电阻模型的B常数
Beta = 3434
# 拟合温度区间的下限
Tmin = 0
# 拟合温度区间的上限
Tmax = 140
calculate_thermistor_coeffs(3, Rload, R_25, Beta, Tmin, Tmax, True)
