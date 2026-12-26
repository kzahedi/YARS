function [ ] = ySendInteger( handle, i )
%YSENDINTEGER Send one integer to YARS

is = yStrOfInt(i);
cmd = sprintf('i%s',is);
fwrite(handle, cmd);

end
