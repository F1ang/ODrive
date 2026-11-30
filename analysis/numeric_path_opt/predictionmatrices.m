% 构造预测时域内的状态和输入映射矩阵，A 表示离散状态转移矩阵，B 表示离散输入矩阵，C 表示输出矩阵，N 表示预测步数
function [Phi, Gamma, Lambda] = predictionmatrices(A, B, C, N)
%UNTITLED2 Summary of this function goes here
%   Detailed explanation goes here

% 单步状态维数
n = size(A,1);
% 初始状态项的增广矩阵
Atilde = [A; zeros((N-1)*n, n)];
% 各步状态之间的块约束矩阵
k = [zeros(n, N*n); -kron(eye(N-1), A) zeros((N-1)*n,n)] + eye(N*n);

% 将初始状态映射为预测状态序列的矩阵
Phi = k\Atilde;
% 将输入序列映射为预测状态序列的矩阵
Gamma = k\kron(eye(N), B);
% 将预测状态序列映射到输出序列的矩阵
Lambda = kron(eye(N), C);

end

