#!/usr/bin/env python3
"""Réunit les deux couleurs d'une pièce (…_c1.3mf + …_c2.3mf) en un seul 3MF : un objet, deux parties colorées.
Usage : python3 merge3mf.py out/mtg_i2_wing   (écrit out/mtg_i2_wing_2couleurs.3mf)"""
import re, sys, zipfile
base, col1, col2, n1, n2 = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5]
def mesh(f):
    s = zipfile.ZipFile(f).read("3D/3dmodel.model").decode()
    return re.search(r"<mesh>.*?</mesh>", s, re.S).group(0)
m1, m2 = mesh(base + "_c1.3mf"), mesh(base + "_c2.3mf")
model = f'''<?xml version="1.0" encoding="UTF-8"?>
<model unit="millimeter" xml:lang="fr-FR" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">
 <resources>
  <basematerials id="10">
   <base name="{n1}" displaycolor="{col1}"/>
   <base name="{n2}" displaycolor="{col2}"/>
  </basematerials>
  <object id="1" name="{n1}" type="model" pid="10" pindex="0">{m1}</object>
  <object id="2" name="{n2}" type="model" pid="10" pindex="1">{m2}</object>
  <object id="3" name="{base.split('/')[-1]}" type="model">
   <components><component objectid="1"/><component objectid="2"/></components>
  </object>
 </resources>
 <build><item objectid="3"/></build>
</model>'''
ct = '''<?xml version="1.0" encoding="UTF-8"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>'''
rels = '''<?xml version="1.0" encoding="UTF-8"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>'''
with zipfile.ZipFile(base + "_2couleurs.3mf", "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("[Content_Types].xml", ct); z.writestr("_rels/.rels", rels); z.writestr("3D/3dmodel.model", model)
print("ok", base + "_2couleurs.3mf")
