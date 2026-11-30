% limits
% 电流上限
Imax = 64; %A
% 允许的最大电压
Umax = 22; %V
% 电流范围
Irange = 100; %A. Range for plotting current
% 绘图采用的机械角速度上限
omegaMax = 2000; %rad/s mechanical. For plotting voltage ellipses
% 相邻电压椭圆的机械角速度间隔
omegastep = 200; %rad/s mechanical. For plotting voltage ellipses


%%
%350 kv motor
% 磁链
lambda = 2.24/1000;
% 定子相电感
L = 23e-6;
% 定子相电阻
R = 32e-3;
% pp 表示电机极对数，Poles 表示电机磁极总数
pp = 7; Poles = pp*2;
% d轴电感
Ld = L;
% q轴电感
Lq = L;

% %%
% % Donkey
% kv = 820;
% lambda = 60/(kv*2*pi*pp*sqrt(3));
% L = 8e-6; %Guess! TODO: measure
% R = 30e-3; %Guess! TODO: measure
% pp = 7; Poles = pp*2;
% Ld = L;
% Lq = L;

%%
% 电流网格的取样间隔
Istep = Irange/400;
% 绘制等值线的d轴电流网格
Idplt = repmat(-Irange:Istep:Irange,801,1);
% 绘制等值线的q轴电流网格
Iqplt = repmat((-Irange:Istep:Irange)',1,801);
% 相电压幅值上限的平方
UmaxSq = (Umax/sqrt(3))^2;

% 生成电流圆的角度参数
t = linspace(0,2*pi);
% 电流极限圆上的d轴电流
IdMaxt = Imax*cos(t);
% 电流极限圆上的q轴电流
IqMaxt = Imax*sin(t);

%%
figure(1)
plot(IdMaxt, IqMaxt);

hold on;

%Plot torque
%[c,h] = contour(Idplt,Iqplt, (Poles/2).*(3/2).*(lambda.*Iqplt + (Ld-Lq).*Iqplt.*Idplt), -5:0.25:5);
%clabel(c,h,'LabelSpacing',500);

%Plot voltage ellipses
% 电压椭圆方程中的磁链幅值平方
EllRHS = Ld^2.*(lambda/Ld + Idplt).^2 + Lq^2.*Iqplt.^2;
% 各电流组合达到电压上限时的电角速度
omegaAtEllipse = sqrt(UmaxSq./EllRHS);
% c 表示等值线数据，h 表示图形句柄
[c,h] = contour(Idplt,Iqplt, omegaAtEllipse./(Poles/2), 0:omegastep:omegaMax);
clabel(c,h,'LabelSpacing',500);
xlabel 'Id (A)'
ylabel 'Iq (A)'
colormap(jet)
c = colorbar;
%c.Label.String = 'Speed (rad/s)';
ylabel(c,'Speed (mechanical rad/s)')
grid on
axis equal

%plot infinite speed point
plot(-lambda/Ld, 0, 'r*');

hold off;

%%
figure(2)

%fw range
t = linspace(pi/2,pi);
IdMaxt = Imax*cos(t);
IqMaxt = Imax*sin(t);
% 电流与电压约束下的转矩曲线
Tmaxt = (Poles/2).*(3/2).*(lambda.*IqMaxt + (Ld-Lq).*IqMaxt.*IdMaxt);
% 电流极限圆上各点的磁链幅值平方
EllRHSmaxt = Ld^2.*(lambda/Ld + IdMaxt).^2 + Lq^2.*IqMaxt.^2;
% 转矩边界上对应的角速度
omegamaxt = sqrt(UmaxSq./EllRHSmaxt);

%MTPA range
% 最大转矩电流比工作点的d轴电流
MTPAmaxtId = 0; %TODO make work for salient machines
% 最大转矩电流比工作点的q轴电流
MTPAmaxtIq = Imax;
% 最大转矩电流比工作点的转矩
TmaxtMTPA = (Poles/2).*(3/2).*(lambda.*MTPAmaxtIq + (Ld-Lq).*MTPAmaxtIq.*MTPAmaxtId);
Tmaxt = [repmat(TmaxtMTPA, 1, 100) Tmaxt];
omegamaxt = [linspace(0,omegamaxt(1)) omegamaxt];

%Present mechanical speed
omegamaxt = omegamaxt./(Poles/2);

% 转矩边界处的机械功率
Pmaxt = Tmaxt.*omegamaxt;

%plotyy(t, Tmaxt, t, omegamaxt);
%plotyy(t, Tmaxt, t, Pmaxt);
%plotyy(t, Pmaxt, t, omegamaxt);

h = plotyy(omegamaxt, Tmaxt, omegamaxt, Pmaxt);
grid on
xlabel 'Speed (mechanical rad/s)'
ylabel 'Torque (Nm)'
ylabel(h(2), 'Power (W)');