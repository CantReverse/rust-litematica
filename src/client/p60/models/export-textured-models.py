"""Export exact UVs, material slots and compressed texture mips from local Rust."""
from pathlib import Path
import argparse,json,struct,math,hashlib
out=Path(__file__).resolve().parent
target=out/'model-assets.bin'
if not __debug__:
    raise SystemExit('Run Python without -O so asset validation stays enabled.')
if 'env' not in globals():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rust-dir',type=Path,default=Path(r'C:\Program Files (x86)\Steam\steamapps\common\Rust'),
                        help='Installed Rust directory containing Bundles (default: Steam on C:)')
    parser.add_argument('--force',action='store_true',help='Replace an existing local pack after a successful export')
    args=parser.parse_args()
    if target.exists() and not args.force:
        parser.error('model-assets.bin already exists. Reuse it or pass --force to regenerate.')
    source=args.rust_dir/'Bundles'/'shared'
    missing=[name for name in ('content.bundle','assetscenes.bundle') if not (source/name).is_file()]
    if not any(source.glob('textures.*.bundle')):
        missing.append('textures.*.bundle')
    if missing:
        parser.error(f"Missing {', '.join(missing)} in {source}. Set --rust-dir to the Rust installation folder.")
    print('Reading installed Rust assets. Loading the bundles may take several minutes.',flush=True)
    exec(compile((out/'extract-models.py').read_text(encoding='utf-8').split('exports=[]')[0],'extract-models.py','exec'))
    missing=[path for _,_,path in requests if path not in prefab_objects]
    if missing:
        raise SystemExit('This Rust installation is missing P60 prefabs:\n'+'\n'.join(missing))
    exec(compile((out/'texture-bundles.py').read_text(encoding='utf-8'),'texture-bundles.py','exec'))
    texture_bundles=register_textures(env,source)
tex_readers=[];tex_keys={};tex_rows=[];mat_rows=[];mat_keys={};models=[];model_rows=[]
NONE=0xffffffff
def texture(ptr,srgb):
    if not ptr.path_id:return NONE
    ob=ptr.deref();key=(ob.assets_file.name,ob.path_id,srgb)
    if key in tex_keys:return tex_keys[key]
    t=ob.read();formats={10:71,12:77,24:95,25:98,26:80,27:83,4:28}
    assert t.m_TextureFormat in formats,(t.m_Name,t.m_TextureFormat)
    fmt=formats[t.m_TextureFormat]
    if srgb:fmt={71:72,77:78,98:99,28:29}.get(fmt,fmt)
    index=len(tex_readers);tex_keys[key]=index;tex_readers.append(t)
    tex_rows.append({'name':t.m_Name,'asset':ob.assets_file.name,'id':ob.path_id,'width':t.m_Width,'height':t.m_Height,'mips':t.m_MipCount,'unity_format':t.m_TextureFormat,'dxgi_format':fmt,'srgb':srgb,'first_mip':0 if grade>=0 else max(0,int(math.log2(max(t.m_Width,t.m_Height)/1024)))})
    return index
def material(ob):
    assert ob is not None,'Missing assigned material'
    key=(ob.assets_file.name,ob.path_id)
    if key in mat_keys:return mat_keys[key]
    d=ob.read_typetree();props=d['m_SavedProperties'];te=dict(props['m_TexEnvs']);fl=dict(props['m_Floats']);co=dict(props['m_Colors'])
    indices=[]
    for name in ['_MainTex','_BumpMap','_MetallicGlossMap','_OcclusionMap']:
        indices.append(texture(PPtr(**te[name]['m_Texture'],assetsfile=ob.assets_file),name=='_MainTex') if name in te else NONE)
    st=te.get('_MainTex',{'m_Scale':{'x':1,'y':1},'m_Offset':{'x':0,'y':0}})
    uv=[st['m_Scale']['x'],st['m_Scale']['y'],st['m_Offset']['x'],st['m_Offset']['y']]
    color=[co.get('_Color',dict(r=1,g=1,b=1,a=1))[k] for k in 'rgba']
    surface=[fl.get('_BumpScale',1),fl.get('_Metallic',0),fl.get('_Glossiness',.5),fl.get('_OcclusionStrength',1)]
    flags=[fl.get('_Cutoff',.5) if fl.get('_Mode',0)==1 else -1,fl.get('_OcclusionUVSet',0),fl.get('_ApplyVertexColor',0)*fl.get('_ApplyVertexColorStrength',1),1 if indices[2]!=NONE else 0]
    index=len(mat_rows);mat_keys[key]=index
    mat_rows.append({'name':d['m_Name'],'asset':ob.assets_file.name,'id':ob.path_id,'textures':indices,'uv':uv,'color':color,'surface':surface,'flags':flags,'properties':props})
    return index
def direction(v,chain,normal=False):
    for t in reversed(chain):
        scale=vec(t['m_LocalScale']);v=rotate(t['m_LocalRotation'],[a/b if normal and b else a*b for a,b in zip(v,scale)])
    length=math.sqrt(sum(x*x for x in v));return [x/length for x in v] if length else [0,1,0]
for canonical,grade,path in requests:
    vertices=[];indices=[];groups=[];parts=gather(prefab_objects[path]);evidence=[]
    for part in parts:
        m=part['mesh'];start=len(vertices);count=len(m['vertices']);chain=part['chain']
        assert len(m['uv'])==count,(path,m['name'],'missing UV')
        assert len(m['normals'])==count,(path,m['name'],'missing normal')
        assert len(m['tangents'])==count,(path,m['name'],'missing tangent')
        parity=math.prod(math.prod(vec(t['m_LocalScale'])) for t in chain)
        for i,v in enumerate(m['vertices']):
            n=direction(m['normals'][i],chain,True);raw_t=m['tangents'][i][:3]
            if not all(math.isfinite(x) for x in raw_t):
                # A few shipped decorative vertices have NaN tangents. Rebuild
                # from their original triangle UVs; do not substitute artwork.
                raw_t=None
                for tri in m['triangles']:
                    if i not in tri:continue
                    a,b,c=tri;e1=[m['vertices'][b][k]-m['vertices'][a][k] for k in range(3)];e2=[m['vertices'][c][k]-m['vertices'][a][k] for k in range(3)]
                    u1,v1=[m['uv'][b][k]-m['uv'][a][k] for k in range(2)];u2,v2=[m['uv'][c][k]-m['uv'][a][k] for k in range(2)];det=u1*v2-u2*v1
                    if abs(det)>1e-12:raw_t=[(e1[k]*v2-e2[k]*v1)/det for k in range(3)];break
                if raw_t is None:raw_t=[0,1,0] if abs(m['normals'][i][1])<.9 else [1,0,0]
            t=direction(raw_t,chain)
            uv2=m['uv2'][i] if len(m['uv2'])==count else m['uv'][i]
            color=m['colors'][i] if len(m['colors'])==count else [1,1,1,1]
            values=transform(v,chain)+n+t+[m['tangents'][i][3]*(-1 if parity<0 else 1)]+m['uv'][i]+uv2+color
            assert len(values)==18 and all(math.isfinite(x) for x in values)
            vertices.append(values)
        mids=[]
        for sub,triangles in enumerate(m['submeshes']):
            if not triangles:continue
            mid=material(part['materials'][min(sub,len(part['materials'])-1)])
            first=len(indices);indices.extend(start+i for tri in triangles for i in tri);groups.append([first,len(indices)-first,mid]);mids.append(mid)
        evidence.append({'node':part['node'],'mesh':m['name'],'asset':m['asset'],'id':m['id'],'materials':mids,'transforms':chain})
    low=[min(v[k] for v in vertices) for k in range(3)];high=[max(v[k] for v in vertices) for k in range(3)]
    models.append((vertices,indices,groups,low+high,path))
    model_rows.append({'canonical':canonical,'grade':grade,'source_prefab':path,'vertices':len(vertices),'triangles':len(indices)//3,'groups':groups,'parts':evidence,'bounds':{'min':low,'max':high}})
    print(len(models),Path(path).name,len(vertices),len(groups),flush=True)
assert len(models)==144
pack=out/'model-assets.bin.tmp'
with pack.open('wb') as f:
    f.write(b'RLMAT050');f.write(struct.pack('<3I',len(models),len(mat_rows),len(tex_rows)))
    for vertices,indices,groups,bounds,path in models:
        f.write(struct.pack('<3I6f',len(vertices),len(indices),len(groups),*bounds))
        name=path.encode()+b'\0';name+=b'\0'*((-len(name))%4);f.write(struct.pack('<I',len(name)));f.write(name)
        f.write(struct.pack('<%df'%(len(vertices)*18),*(x for v in vertices for x in v)))
        f.write(struct.pack('<%dI'%len(indices),*indices));f.write(struct.pack('<%dI'%(len(groups)*3),*(x for g in groups for x in g)))
    for m in mat_rows:f.write(struct.pack('<4I16f',*m['textures'],*m['uv'],*m['color'],*m['surface'],*m['flags']))
    for tx,row in zip(tex_readers,tex_rows):
        data=tx.get_image_data();row['source_sha256']=hashlib.sha256(data).hexdigest();row['source_width']=row['width'];row['source_height']=row['height'];skip=0
        for _ in range(row['first_mip']):
            block=8 if row['dxgi_format'] in [71,72,80] else 16
            skip+=row['width']*row['height']*4 if row['dxgi_format'] in [28,29] else ((row['width']+3)//4)*((row['height']+3)//4)*block
            row['width']=max(1,row['width']//2);row['height']=max(1,row['height']//2);row['mips']-=1
        data=data[skip:];row['bytes']=len(data);row['sha256']=hashlib.sha256(data).hexdigest()
        f.write(struct.pack('<5I',row['width'],row['height'],row['mips'],row['dxgi_format'],len(data)));f.write(data);f.write(b'\0'*((-len(data))%4))
with pack.open('rb') as f:digest=hashlib.file_digest(f,'sha256').hexdigest()
evidence={'source':'Installed Rust client; read-only','models':model_rows,'materials':mat_rows,'textures':tex_rows,'pack_bytes':pack.stat().st_size,'pack_sha256':digest,'method':'Original renderer material slots, mesh UV0/UV1, normals/tangents, base color/normal/metallic-smoothness/AO textures and original compressed mip chains. No generated material patterns or face labels. Dynamic weather, reflections, emission effects and skins are outside the preview renderer.'}
# Keep the checked-in P60 evidence intact even if the game has been updated.
local_evidence=out/'texture-evidence.local.json'
temp_evidence=out/'texture-evidence.local.json.tmp'
temp_evidence.write_text(json.dumps(evidence,indent=2)+'\n',encoding='utf-8')
pack.replace(target)
temp_evidence.replace(local_evidence)
print('EXPORTED',len(models),'models',len(mat_rows),'materials',len(tex_rows),'textures',target.stat().st_size,'bytes',flush=True)
