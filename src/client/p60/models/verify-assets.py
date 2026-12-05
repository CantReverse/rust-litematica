from pathlib import Path
import json,struct,hashlib,math
out=Path(__file__).resolve().parent
data=(out/'model-assets.bin').read_bytes();e=json.loads((out/'texture-evidence.json').read_text());offset=0
def take(fmt):
    global offset
    result=struct.unpack_from(fmt,data,offset);offset+=struct.calcsize(fmt);return result
assert data[:8]==b'RLMAT050';offset=8
mc,materials,textures=take('<3I');assert mc==144 and materials==90 and textures==253
old=json.loads((out.parents[3]/'research/inputs/models/p48/render-models.json').read_text());maximum_error=0;triangles=0
for model in old:
    vc,ic,gc=take('<3I');bounds=take('<6f');size,=take('<I');offset+=size
    vertices=[take('<18f') for _ in range(vc)];indices=take('<%dI'%ic);groups=[take('<3I') for _ in range(gc)]
    assert ic==len(model['triangles'])*3
    for n,tri in enumerate(model['triangles']):
        for k,index in enumerate(tri):
            actual=vertices[indices[n*3+k]];expected=model['vertices'][index]
            maximum_error=max(maximum_error,max(abs(a-b) for a,b in zip(actual[:3],expected)))
    assert all(math.isfinite(x) for v in vertices for x in v)
    assert all(first+count<=ic and material<materials for first,count,material in groups)
    triangles+=ic//3
assert maximum_error<1e-5
offset+=materials*80
for t in e['textures']:
    w,h,mips,fmt,size=take('<5I');assert (w,h,mips,fmt,size)==(t['width'],t['height'],t['mips'],t['dxgi_format'],t['bytes'])
    payload=data[offset:offset+size];assert hashlib.sha256(payload).hexdigest()==t['sha256'];offset+=size;offset+=(-size)%4
assert offset==len(data) and hashlib.sha256(data).hexdigest()==e['pack_sha256']
result={'models':mc,'materials':materials,'textures':textures,'triangles':triangles,'geometry_max_error':maximum_error,'pack_sha256':e['pack_sha256'],'original_geometry_preserved':True,'texture_payload_hashes_verified':True,'failures':0}
(out/'asset-validation.json').write_text(json.dumps(result,indent=2)+'\n')
print('Original geometry, material ranges, UV/tangent finiteness and all texture payload hashes: failures=0; triangles='+str(triangles)+'; max_position_error='+str(maximum_error))
