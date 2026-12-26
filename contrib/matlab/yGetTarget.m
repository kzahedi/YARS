function [ target ] = yGetTarget( handle )
%YGETTARGET Ask where the robot shall go: the velocity along x and y in m/s
%   and where its front shall point, in degrees

ySendString(handle,'GET TARGET');
target = yReadDoubleVector(handle);

end
