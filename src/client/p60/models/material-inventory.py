inventory={}
for canonical,grade,path in requests:
    for part in gather(prefab_objects[path]):
        for m in part['materials']:
            if not m:continue
            key=(m.assets_file.name,m.path_id)
            if key in inventory:continue
            d=m.read_typetree();props=d['m_SavedProperties'];textures=[]
            for name,t in props['m_TexEnvs']:
                if name not in ['_MainTex','_BumpMap','_MetallicGlossMap','_OcclusionMap','_DetailAlbedoMap','_DetailNormalMap']:continue
                if not t['m_Texture']['m_PathID']:continue
                tx=PPtr(**t['m_Texture'],assetsfile=m.assets_file).read()
                textures.append({'property':name,'name':tx.m_Name,'format':tx.m_TextureFormat,'width':tx.m_Width,'height':tx.m_Height,'mips':tx.m_MipCount,'transform':t})
            inventory[key]={'name':d['m_Name'],'file':m.assets_file.name,'id':m.path_id,'grade':grade,'textures':textures,'properties':props,'keywords':d.get('m_ValidKeywords',d.get('m_ShaderKeywords',''))}
(out/'material-inventory.json').write_text(json.dumps(list(inventory.values()),indent=2))
print('Materials',len(inventory),'Building materials',sum(v['grade']>=0 for v in inventory.values()),flush=True)
for v in inventory.values():print(v['name'],v['grade'],[(t['property'],t['name'],t['width'],t['height'],t['format']) for t in v['textures']],flush=True)
