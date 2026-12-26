function [ path ] = yGetPath( handle )
%YGETPATH Ask the way to go, a line on the ground: x and y of each point in m

ySendString(handle,'GET PATH');
path = yReadDoubleVector(handle);

end
