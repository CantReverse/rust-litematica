"""Read-only client render mesh export, in deployed prefab coordinates.

Run inside inspect-models.py --interactive to reuse the large loaded bundles.
No collision meshes, placement proxies, textures or skins are substituted.
"""
import re, math, hashlib, json
from pathlib import Path
out=Path(__file__).resolve().parent
if 'env' not in globals():
    import UnityPy
    from UnityPy.classes import PPtr
    source=globals().get('source', Path(r'C:\Program Files (x86)\Steam\steamapps\common\Rust\Bundles\shared'))
    env=UnityPy.load(str(source/'content.bundle'));env.load_file(str(source/'assetscenes.bundle'))
if 'manifest' not in globals():
    manifest=next(a.container['assets/manifest.asset'].read_typetree() for a in env.assets if 'assets/manifest.asset' in a.container)
from UnityPy.helpers.MeshHelper import MeshHandler
guid_paths={r['guid']:r['name'].lower() for r in manifest['guidPaths']+manifest['prefabProperties']}
if 'prefab_objects' not in globals():
    prefab_objects={}
    # AssetSceneManifest.json also places some deployables (the furnace and
    # large box on newer installs) in bootstrap. Keep exact prefab paths.
    for scene in env.assets:
        if scene.name not in ('BuildPlayer-AssetScene-prefabs','BuildPlayer-AssetScene-bootstrap'):
            continue
        for ob in scene.objects.values():
            if ob.type.name=='GameObject':
                name=ob.read().m_Name.lower()
                if name.startswith('assets/') and name.endswith('.prefab'):prefab_objects[name]=ob
component_cache={}
def components(go):
    key=(go.assets_file.name,go.path_id)
    if key not in component_cache:
        result=[]
        for cp in go.read().m_Component:
            ob=cp.component.deref();t=ob.read_typetree();typ=ob.type.name
            if typ=='MonoBehaviour':typ=PPtr(**t['m_Script'],assetsfile=ob.assets_file).read().m_Name
            result.append((typ,ob,t))
        component_cache[key]=result
    return component_cache[key]
def vec(v):return [v['x'],v['y'],v['z']]
def rotate(q,v):
    x,y,z,w=[q[k] for k in ('x','y','z','w')];length=math.sqrt(x*x+y*y+z*z+w*w);x/=length;y/=length;z/=length;w/=length
    tx=2*(y*v[2]-z*v[1]);ty=2*(z*v[0]-x*v[2]);tz=2*(x*v[1]-y*v[0])
    return [v[0]+w*tx+y*tz-z*ty,v[1]+w*ty+z*tx-x*tz,v[2]+w*tz+x*ty-y*tx]
def transform(v,chain):
    for t in reversed(chain):
        v=rotate(t['m_LocalRotation'],[a*b for a,b in zip(v,vec(t['m_LocalScale']))]);v=[a+b for a,b in zip(v,vec(t['m_LocalPosition']))]
    return v
mesh_cache={}
def mesh_data(ptr):
    ob=ptr.deref();key=(ob.assets_file.name,ob.path_id)
    if key not in mesh_cache:
        m=ob.read();mh=MeshHandler(m);mh.process()
        mesh_cache[key]={'name':m.m_Name,'asset':ob.assets_file.name,'id':ob.path_id,'vertices':[list(v) for v in mh.m_Vertices], 'triangles':[list(t) for sub in mh.get_triangles() for t in sub], 'submeshes':[[list(t) for t in sub] for sub in mh.get_triangles()], 'normals':[list(v[:3]) for v in mh.m_Normals] if mh.m_Normals else [], 'tangents':[list(v) for v in mh.m_Tangents] if mh.m_Tangents else [], 'uv':[list(v[:2]) for v in mh.m_UV0] if mh.m_UV0 else [], 'uv2':[list(v[:2]) for v in mh.m_UV1] if mh.m_UV1 else [], 'colors':[list(v) for v in mh.m_Colors] if mh.m_Colors else []}
    return mesh_cache[key]

building_paths=re.findall(r'\{"([^"]+)",static_cast<Role>',(out.parent/'building_piece.h').read_text(encoding='utf-8'))
deployable_paths=re.findall(r'\{"([^"]+)",\d+u,Kind::',(out.parent/'deployable_catalog.h').read_text(encoding='utf-8'))
if (len(building_paths), len(deployable_paths)) != (20, 44):
    raise ValueError('The P60 catalog requires 20 building pieces and 44 deployables.')
grades=['twig','wood','stone','metal','toptier']
requests=[(p,g,p[:-7]+'.'+grade+'.prefab') for p in building_paths for g,grade in enumerate(grades)]+[(p,-1,p) for p in deployable_paths]
requests=[(p,g,s.replace('floor.triangle.frame.'+grades[g], 'floor.triangle.'+grades[g]+'.frame') if g>=0 and '/floor.triangle.frame/' in s and g!=3 else s.replace('block.stair.spiral.triangle.','stairs.triangle.spiral.') if g>=0 and '/stairs.spiral.triangle/' in s else s) for p,g,s in requests]
unhandled=[]
def gather(go,chain=(),root=True,visited=()):
    name=go.read().m_Name;comps=components(go)
    tr=next((d for typ,ob,d in comps if typ=='Transform'),None)
    if not root and not go.read().m_IsActive:return []
    chain=chain+(tr,) if tr and not root else chain
    result=[];excluded=set();overrides={};selected=set()
    # Select one renderer per LOD group, preserving the actual authored mesh.
    for typ,ob,d in comps:
        if typ=='RendererLOD':
            refs=[PPtr(**s['renderer'],assetsfile=ob.assets_file) for s in d['States'] if s['renderer']['m_PathID']]
            excluded.update((r.assetsfile.name,r.path_id) for r in refs)
            # Renderer groups retain authored LOD0. Mesh-swap groups use LOD1.
            if refs:selected.add((refs[0].assetsfile.name,refs[0].path_id))
        elif typ=='LODGroup':
            lods=[s for s in d['m_LODs'] if s.get('renderers')]
            for s in lods:
                excluded.update((ob.assets_file.name,r['renderer']['m_PathID']) for r in s['renderers'])
            if lods:selected.update((ob.assets_file.name,r['renderer']['m_PathID']) for r in lods[0]['renderers'])
        elif typ=='MeshLOD':
            refs=[PPtr(**s['mesh'],assetsfile=ob.assets_file) for s in d['States'] if s['mesh']['m_PathID']]
            if refs:overrides[name]=refs[min(1,len(refs)-1)]
        elif typ.startswith('ConditionalModel'):
            path=guid_paths.get(d.get('prefab',{}).get('guid',''))
            # No neighbour state is stored in a blueprint: use authored complete,
            # untrimmed variants. Side/corner/wallpaper alternatives are excluded.
            if typ=='ConditionalModel' and (name.lower() in ('full','default','normal','model','roof.full','roof.triangle.full','ramp.75') or name.lower().startswith('wall_')) and path:
                if path in visited:raise RuntimeError('Conditional cycle '+path)
                result+=gather(prefab_objects[path],chain,True,visited+(path,))
            elif typ=='ConditionalModel':unhandled.append({'node':name,'prefab':path,'tests':[t for t,o,v in comps if t.startswith('ModelCondition')]})
    # RendererLOD may live above its renderer children. Pass selected identities
    # through a scoped filter shared by the recursive subtree.
    def collect(node,parent_chain,is_root=False):
        nd=node.read();cs=components(node)
        if not is_root and not nd.m_IsActive:return
        tr2=next((d for t,o,d in cs if t=='Transform'),None)
        ch=parent_chain+(tr2,) if tr2 and not is_root else parent_chain
        # Nested LOD/conditional groups own their children.
        if node.path_id!=go.path_id and any(t in ('RendererLOD','LODGroup') or t.startswith('ConditionalModel') for t,o,d in cs):
            result.extend(gather(node,parent_chain,False,visited));return
        mr=next(((o,d) for t,o,d in cs if t in ('MeshRenderer','SkinnedMeshRenderer')),None)
        mf=next(((o,d) for t,o,d in cs if t=='MeshFilter'),None)
        local_override=None
        for t,o,d in cs:
            if t=='MeshLOD':
                refs=[PPtr(**s['mesh'],assetsfile=o.assets_file) for s in d['States'] if s['mesh']['m_PathID']]
                if refs:local_override=refs[min(1,len(refs)-1)]
        if mr:
            ro,rd=mr;key=(ro.assets_file.name,ro.path_id)
            enabled=(key in selected) if key in excluded else bool(rd['m_Enabled'])
            # Shadow-only renderers and runtime visual modules aren't the base.
            if enabled and rd.get('m_CastShadows')!=3 and not ('empty' in nd.m_Name.lower()):
                ptr=local_override or (PPtr(**mf[1]['m_Mesh'],assetsfile=mf[0].assets_file) if mf else PPtr(**rd['m_Mesh'],assetsfile=ro.assets_file))
                if ptr.path_id:
                    m=mesh_data(ptr);result.append({'mesh':m,'chain':ch,'node':nd.m_Name,'materials':[PPtr(**ref,assetsfile=ro.assets_file).deref() if ref['m_PathID'] else None for ref in rd['m_Materials']]})
        if tr2:
            for ref in tr2['m_Children']:
                child=PPtr(**ref,assetsfile=node.assets_file).read().m_GameObject.deref()
                collect(child,ch)
    collect(go,chain,True)
    return result

exports=[]
for canonical,grade,path in requests:
    if path not in prefab_objects:
        print('MISSING ROOT',path,flush=True);continue
    parts=gather(prefab_objects[path]);vertices=[];triangles=[];evidence=[]
    for part in parts:
        m=part['mesh'];start=len(vertices);vertices.extend(transform(v,part['chain']) for v in m['vertices']);triangles.extend([i+start for i in t] for t in m['triangles'])
        evidence.append({'node':part['node'],'name':m['name'],'asset':m['asset'],'id':m['id'],'triangles':len(m['triangles']),'transforms':part['chain']})
    if not triangles: print('EMPTY',path,flush=True)
    else:
        bounds={'min':[min(v[k] for v in vertices) for k in range(3)],'max':[max(v[k] for v in vertices) for k in range(3)]}
        assert all(math.isfinite(x) and abs(x)<50 for v in vertices for x in v),(path,bounds)
        exports.append({'canonical':canonical,'grade':grade,'source_prefab':path,'parts':evidence,'vertices':vertices,'triangles':triangles,'bounds':bounds})
        print(grade,Path(path).name,len(parts),len(triangles),flush=True)
(out/'render-models.json').write_text(json.dumps(exports,separators=(',',':')))
(out/'conditional-models.json').write_text(json.dumps(unhandled,indent=2))
print('EXPORTED',len(exports),'EXPECTED',len(requests),flush=True)
