# bid.py FILE.so HEX : give a driver that compiles shaders exactly like an earlier one that one's build id (Mesa keys its shader cache on it)
import sys
new=bytes.fromhex(sys.argv[2]); d=open(sys.argv[1],'rb').read(); pre=b'\x04\0\0\0\x14\0\0\0\x03\0\0\0GNU\0'
assert d.count(pre)==1; i=d.index(pre)+len(pre); print(d[i:i+20].hex(),'->',new.hex()); open(sys.argv[1],'wb').write(d[:i]+new+d[i+20:])
