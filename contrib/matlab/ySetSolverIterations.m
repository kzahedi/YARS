function [ ] = ySetSolverIterations( handle, solverIterations )
%YSETSOLVERITERATIONS Set how often the solver goes over all joints and contacts
%   within one physics step, from the next physics step on. YARS ends with a
%   message if the number is not from 1 to 10000.

ySendString(handle,'SET SOLVER ITERATIONS');
ySendInteger(handle,solverIterations);

end
