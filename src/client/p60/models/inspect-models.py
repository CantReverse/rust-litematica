from pathlib import Path
import sys, json
root=Path(__file__).resolve().parents[4] / 'research'
sys.path.insert(0,str(root/'tools/asset-python'))
import UnityPy
from UnityPy.classes import PPtr
out=Path(__file__).resolve().parent
source=Path(r'C:\Program Files (x86)\Steam\steamapps\common\Rust\Bundles\shared')
print('Loading current client model assets',flush=True)
env=UnityPy.load(str(source/'content.bundle'))
env.load_file(str(source/'assetscenes.bundle'))
def tree(go,depth=0):
    d=go.read();row={'name':d.m_Name,'active':d.m_IsActive,'components':[],'children':[]}
    for cp in d.m_Component:
        ob=cp.component.deref();t=ob.read_typetree();typ=ob.type.name
        if typ=='MonoBehaviour':typ=PPtr(**t['m_Script'],assetsfile=ob.assets_file).read().m_Name
        if typ=='Transform':
            row['transform']={k:v for k,v in t.items() if k.startswith('m_Local')}
            row['children']=[tree(c.read().m_GameObject.deref(),depth+1) for c in ob.read().m_Children]
        else:
            row['components'].append({'type':typ,'file':ob.assets_file.name,'id':ob.path_id,'data':t})
    return row
names=['cupboard.tool.deployed','furnace','workbench2.deployed','storage_barrel_b','box.wooden.large','wall.stone','wall.twig','wall.metal','wall.toptier','foundation.stone','block.stair.lshape']
roots={}
for af in env.assets:
    if af.name!='BuildPlayer-AssetScene-prefabs':continue
    for obj in af.objects.values():
        if obj.type.name!='GameObject':continue
        go=obj.read();path=go.m_Name.lower()
        if path.startswith('assets/prefabs/building core/') and path.endswith('.prefab'): roots[path]=obj.path_id
        if Path(path).stem not in names or not path.startswith('assets/'):continue
        print(path,flush=True)
        (out/(Path(path).stem+'.hierarchy.json')).write_text(json.dumps(tree(obj),indent=2))
(out/'building-model-roots.json').write_text(json.dumps(roots,indent=2))
print('Building prefab roots',len(roots),flush=True)
if '--interactive' in sys.argv:
    import code
    code.interact(local=globals(),banner='Asset environment ready',exitmsg='Asset inspection complete')
