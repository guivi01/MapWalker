"""Extract Tenerife building parts from Spain's INSPIRE Cadastre download.
Run python assets/laguna_survey.py <38023 zip> <38900 zip> with pyproj and shapely.
Coordinates are MapWalker metres from the cathedral preset, positive south.
"""
from pathlib import Path
from xml.etree import ElementTree as ET
import math, struct, sys, zipfile
from pyproj import Transformer
from shapely.geometry import Polygon
from shapely import transform

lat,lon=28.488871,-16.316197
scale=111320*math.cos(math.radians(lat))
geo=Transformer.from_crs(32628,4326,always_xy=True)

def project(x,y):
    a,b=geo.transform(x,y)
    return ((a-lon)*scale,(lat-b)*111320)
def records(archive,suffix):
    path=next(n for n in archive.namelist() if n.endswith('.'+suffix+'.gml'))
    for _,member in ET.iterparse(archive.open(path)):
        if member.tag.endswith('}featureMember'):
            yield member.findtext('.//{*}localId').split('_')[0],member
            member.clear()
def extract(archive):
    years={ref:int((m.findtext('.//{*}beginning') or '0').split('-')[0] or 0) for ref,m in records(archive,'building')}
    for ref,m in records(archive,'buildingpart'):
        floors=int(m.findtext('.//{*}numberOfFloorsAboveGround') or '0')
        if not floors: continue
        for patch in m.iterfind('.//{*}PolygonPatch'):
            rings=[]
            for pts in patch.iterfind('.//{*}posList'):
                xy=iter(map(float,pts.text.split()))
                rings.append(list(zip(xy,xy)))
            p=transform(Polygon(rings[0],rings[1:]),project,interleaved=False).buffer(0)
            if p.area>1:
                yield ref,years.get(ref,0),floors,p

def write(entries):
    # One interior sample per above-ground part, weighted by its area. No
    # address, ownership or parcel identifiers are included in the game.
    samples=[]
    for _,year,n,part in entries:
        p=part.representative_point()
        if part.area<3: continue
        samples.append((round(p.x*10),round(p.y*10),round(part.area),n,year))
    return samples

def write_parcels(entries):
    from collections import defaultdict,Counter
    from shapely import union_all, get_parts, set_precision
    # Union the extensions belonging to the same house. Keep major changes
    # of level, merging stairwells and very small outbuildings into the main mass.
    parcels=defaultdict(list)
    for ref,y,f,p in entries: parcels[ref].append((f,p))
    coords=[]
    records=[]
    for ref,parts in sorted(parcels.items()):
        areas=Counter()
        for f,p in parts: areas[f]+=p.area
        main=areas.most_common(1)[0][0]
        grouped=defaultdict(list)
        for f,p in parts:
            grouped[f if p.area>=70 and abs(f-main)>=2 else main].append(p)
        for floors,shapes in grouped.items():
            for poly in get_parts(union_all(shapes,grid_size=.08)):
                if poly.area<18: continue
                poly=set_precision(poly.simplify(.33),.1)
                if poly.geom_type!='Polygon' or poly.is_empty: continue
                sample=poly.representative_point()
                start=len(coords)
                for ring in [poly.exterior,*[r for r in poly.interiors if Polygon(r).area>7]]:
                    points=list(ring.coords)[:-1]
                    coords.append(len(points))
                    for x,z in points: coords.extend((round(x*10),round(z*10)))
                records.append((round(sample.x*10),round(sample.y*10),round(poly.area),floors,start,len(coords)))
    return records,coords

if __name__=='__main__':
    entries=[]
    for code,path in zip(('38023','38900'),sys.argv[1:],strict=True):
        with zipfile.ZipFile(path) as archive:
            assert any(code in n for n in archive.namelist())
            entries.extend(extract(archive))
            print(code,len(entries),'cumulative parts',flush=True)
    samples=write(entries)
    parcels,coords=write_parcels(entries)
    # Little-endian signed 32-bit fields. Rows sorted by north-south position.
    with Path(__file__).with_name('tenerife.bin').open('wb') as out:
        out.write(struct.pack('<4siii',b'TNF1',len(samples),len(parcels),len(coords)))
        for rows,fmt in [(samples,'<5i'),(parcels,'<6i')]:
            for row in sorted(rows,key=lambda r:r[1]):
                out.write(struct.pack(fmt,*row))
        for i in range(0,len(coords),4096):
            chunk=coords[i:i+4096]
            out.write(struct.pack(f'<{len(chunk)}i',*chunk))
    print(len(samples),'samples',len(parcels),'volumes')
