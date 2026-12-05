"""Read only the requested blocks of large UnityFS texture bundles."""
import struct,bisect
from pathlib import Path
from functools import lru_cache
from UnityPy.streams import EndianBinaryReader
from UnityPy.helpers.CompressionHelper import decompress_lz4,decompress_lzma
def decompress(data,size,flags):
    mode=flags&63
    if mode==0:return data
    if mode in (2,3):return decompress_lz4(data,size)
    if mode==1:return decompress_lzma(data)
    raise ValueError('Unsupported bundle compression '+str(mode))
class TextureBundle:
    def __init__(self,path):
        self.path=Path(path)
        with self.path.open('rb') as f:
            r=EndianBinaryReader(f.read(256));assert r.read_string_to_null()=='UnityFS'
            version=r.read_u_int();player=r.read_string_to_null();engine=r.read_string_to_null()
            size=r.read_long();compressed=r.read_u_int();uncompressed=r.read_u_int();flags=r.read_u_int()
            assert version>=7 and not flags&0x400, (version,flags,player,engine)
            start=(r.Position+15)&~15
            f.seek(size-compressed if flags&0x80 else start)
            info=EndianBinaryReader(decompress(f.read(compressed),uncompressed,flags))
            self.data_start=start if flags&0x80 else start+compressed
            if flags&0x200:self.data_start=(self.data_start+15)&~15
            info.read_bytes(16);count=info.read_int();self.blocks=[];self.ends=[];uo=0;co=self.data_start
            for _ in range(count):
                us,cs,bf=info.read_u_int(),info.read_u_int(),info.read_u_short()
                self.blocks.append((uo,co,us,cs,bf));uo+=us;co+=cs;self.ends.append(uo)
            self.entries=[]
            for _ in range(info.read_int()):
                off,sz,ef=info.read_long(),info.read_long(),info.read_u_int();name=info.read_string_to_null()
                self.entries.append((name,off,sz,ef))
    @lru_cache(maxsize=8)
    def block(self,i):
        uo,co,us,cs,flags=self.blocks[i]
        with self.path.open('rb') as f:f.seek(co);return decompress(f.read(cs),us,flags)
    def read(self,offset,size):
        result=bytearray();end=offset+size;i=bisect.bisect_right(self.ends,offset)
        while offset<end:
            uo,co,us,cs,flags=self.blocks[i];n=min(end-offset,uo+us-offset)
            if flags&63:
                result.extend(self.block(i)[offset-uo:offset-uo+n])
            else:
                with self.path.open('rb') as f:f.seek(co+offset-uo);result.extend(f.read(n))
            offset+=n;i+=1
        assert len(result)==size
        return bytes(result)
class ResourceSlice:
    def __init__(self,bundle,offset,size):self.bundle=bundle;self.offset=offset;self.Length=size;self.Position=0
    def read_bytes(self,size):
        assert 0<=self.Position<=self.Length-size
        result=self.bundle.read(self.offset+self.Position,size);self.Position+=size;return result
def register_textures(environment,source):
    bundles=[]
    for path in sorted(Path(source).glob('textures.*.bundle')):
        bundle=TextureBundle(path);bundles.append(bundle)
        for name,off,size,flags in bundle.entries:
            if name.lower().endswith(('.ress','.resource')):environment.register_cab(name,ResourceSlice(bundle,off,size))
            else:environment.load_file(bundle.read(off,size),name=name)
        print(path.name,[(n,s) for n,o,s,f in bundle.entries],flush=True)
    return bundles
