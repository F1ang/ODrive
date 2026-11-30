%Params
% 单位电流产生的角加速度
AccelPerA = 3000;
% 电机相电阻
phaseR = 0.033;
% 离散采样周期
Ts = 0.001;
% 优化时域内的步数
N = 50;
% 目标角位置
thetaFinal = 200;
% 初始位置和速度
x0 = [0;0];

%system definition
%X = [theta; omega]
% 连续时间状态矩阵
Ac = [0 1;
     0 0];
% 连续时间输入矩阵
Bc = [0;
     AccelPerA];
% 输出矩阵系数
C = 0;
% 直通矩阵系数
D = 0;

% 连续时间状态空间模型
SYSC = ss(Ac, Bc, [], []);
% 零阶保持离散化后的模型
SYSD = c2d(SYSC, Ts, 'zoh');
% Phi 表示初始状态到预测状态的映射矩阵，Gamma 表示输入序列到预测状态的映射矩阵
[Phi, Gamma] = predictionmatrices(SYSD.a, SYSD.b, SYSD.c, N);

% 约束末端位置与速度的输入矩阵
Df = Gamma(end-1:end,:);
% 末端位置和速度的目标向量
ff = [thetaFinal; 0];

% 最小化铜损的二次目标矩阵
H = 2*eye(N)*(3/2)*phaseR*Ts;
% u 表示优化得到的电流序列，fval 表示最优点的目标函数值
[u, fval] = quadprog(H,[],[],[],Df,ff);

% 按时间步排列的预测状态
xv = reshape(Gamma*u, 2,N)';
% 预测角位置序列
x = xv(:,1);
% 预测角速度序列
v = xv(:,2);

% 电机磁链常数
kv350_lambda = 2.2e-3;
% 功率
power = u.*v.*(3/2)*kv350_lambda;

% 直流母线电压
Vbus = 24;
% 根据功率和母线电压估算的母线电流
Ib = power/Vbus;
% 电机电流序列
Im = u;
% 占空比
duty = Ib./Im;
% 每步母线电容纹波电流的均方值
CapIsqr = (duty.*(Ib-Im)).^2 + ((1-duty).*Ib).^2;
% 电容纹波电流的均方根
CapIrms = sqrt(sum(CapIsqr)/N);
% 电容等效串联电阻
CapR = 0.08;
% 并联电容数
Ncaps = 8;
% 单个电容的电阻损耗
Cappow = (CapIrms/Ncaps)^2 * CapR
