function [ ] = ySetPath( handle, path )
%YSETPATH Say the way to go, a line on the ground: x and y of each point in m.
%   An empty vector takes it away.

ySendString(handle,'SET PATH');
ySendDoubleVector(handle,path);

end
