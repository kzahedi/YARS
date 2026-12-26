function [ ] = ySetTarget( handle, target )
%YSETTARGET Say where the robot shall go: the velocity along x and y in m/s
%   and where its front shall point, in degrees.
%   An empty vector takes it away.

ySendString(handle,'SET TARGET');
ySendDoubleVector(handle,target);

end
