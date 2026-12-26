function [ solverIterations ] = yGetSolverIterations( handle )
%YGETSOLVERITERATIONS Ask how often the solver goes over all joints and contacts
%   within one physics step

ySendString(handle,'GET SOLVER ITERATIONS');
solverIterations = yReadInteger(handle);

end
