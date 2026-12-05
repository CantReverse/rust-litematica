from pathlib import Path
import json,hashlib,math
out=Path(__file__).resolve().parent
models=json.loads((out/'render-models.json').read_text())
assert len(models)==144
def number(x):
    s=format(x,'.8g')
    if '.' not in s and 'e' not in s:s+='.0'
    return s+'f'
def vec(v):return '{'+','.join(number(x) for x in v)+'}'
lines=['#include "model_mesh.h"','// Current installed client render meshes. See model-evidence.json.','namespace model_mesh {','namespace {']
for i,m in enumerate(models):
    # Weld positions; shading is evaluated from the actual surface on the GPU.
    verts=[];indices=[];lookup={}
    for tri in m['triangles']:
        for index in tri:
            v=tuple(round(x,7) for x in m['vertices'][index])
            assert all(math.isfinite(x) for x in v)
            if v not in lookup:lookup[v]=len(verts);verts.append(v)
            indices.append(lookup[v])
    lines+=['const Vertex v'+str(i)+'[]={'+','.join(vec(v) for v in verts)+'};', 'const std::uint32_t i'+str(i)+'[]={'+','.join(map(str,indices))+'};']
    m['vertex_count']=len(verts);m['triangle_count']=len(indices)//3
    del m['vertices'];del m['triangles']
lines+=['const Mesh meshes[]={']
for i,m in enumerate(models):lines.append('{v'+str(i)+',i'+str(i)+','+vec(m['bounds']['min'])+','+vec(m['bounds']['max'])+','+json.dumps(m['source_prefab'])+'},')
lines+=['};','}','std::span<const Mesh> all(){return meshes;}','}']
(out/'model_mesh.generated.cpp').write_text('\n'.join(lines)+'\n')
source=Path(r'C:\Program Files (x86)\Steam\steamapps\common\Rust\Bundles')
sources=[]
for name in ['AssetSceneManifest.json','shared/content.bundle','shared/assetscenes.bundle']:
    p=source/name
    with p.open('rb') as f:digest=hashlib.file_digest(f,'sha256').hexdigest()
    sources.append({'path':str(p),'bytes':p.stat().st_size,'sha256':digest})
evidence={'source':'Installed client, read-only','sources':sources,'mesh_count':len(models),'building_grade_meshes':100,'deployable_meshes':44,'method':'Actual MeshRenderer/MeshLOD/RendererLOD meshes, child TRS composed into prefab-root coordinates. Complete conditional variants for walls/roofs and 0.75m ramp. No textures, skins, neighbour-dependent trimming or runtime effects. No admin/server dependency.', 'documentation':['https://github.com/K0lb3/UnityPy','https://docs.unity3d.com/Manual/class-LODGroup.html'], 'models':models}
(out/'model-evidence.json').write_text(json.dumps(evidence,indent=2)+'\n')
print('Generated',len(models),'models,',sum(m['triangle_count'] for m in models),'triangles;', (out/'model_mesh.generated.cpp').stat().st_size,'source bytes')
