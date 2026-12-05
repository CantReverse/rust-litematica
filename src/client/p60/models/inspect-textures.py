"""Read current prefab meshes and assigned materials without changing game files."""
from pathlib import Path
import sys,json
out=Path(__file__).resolve().parent
print('Loading installed client meshes and materials',flush=True)
script=(out/'extract-models.py').read_text().split('exports=[]')[0]
exec(compile(script,'extract-models.py','exec'))
def materials(go):
    result=[]
    for typ,ob,t in components(go):
        if typ in ('MeshRenderer','SkinnedMeshRenderer'):
            for ref in t['m_Materials']:
                ptr=PPtr(**ref,assetsfile=ob.assets_file)
                if ptr.path_id:
                    mat=ptr.deref();mt=mat.read_typetree()
                    shader=PPtr(**mt['m_Shader'],assetsfile=mat.assets_file).read_typetree()
                    result.append({'node':go.read().m_Name,'id':mat.path_id,'file':mat.assets_file.name,'data':mt,'shader':shader.get('m_ParsedForm',{}).get('m_Name',shader.get('m_Name',''))})
        if typ=='Transform':
            for ref in t['m_Children']:
                result+=materials(PPtr(**ref,assetsfile=ob.assets_file).read().m_GameObject.deref())
    return result
for g in grades:
    path='assets/prefabs/building core/wall/wall.'+g+'.prefab'
    if g=='stone':path='assets/prefabs/building core/wall/wall.stone.full.prefab'
    result=materials(prefab_objects[path])
    (out/('wall-'+g+'-materials.json')).write_text(json.dumps(result,indent=2))
    print(g,[(r['node'],r['data']['m_Name'],r['shader']) for r in result],flush=True)
print('Texture inspection ready',flush=True)
import code
code.interact(local=globals())
