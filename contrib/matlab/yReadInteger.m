function [ i ] = yReadInteger( handle )
%YREADINTEGER Read one integer from YARS

type = fread(handle, 1);

if type ~= 'i'
    sprintf('Error in yReadInteger. Expected i but received %c',type)
end

data = fread(handle, 4);
i = yIntOfData(data);

end
