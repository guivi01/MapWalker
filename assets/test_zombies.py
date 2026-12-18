"""Check the exported zombie library without Blender or a graphics context."""
import json
import math
from pathlib import Path
from struct import unpack_from


def check_model(path):
    data = path.read_bytes()
    magic, version, size, length = unpack_from('<4sIII', data)
    assert magic == b'glTF' and version == 2 and size == len(data)
    doc = json.loads(data[20:20 + length])
    assert len(doc['skins'][0]['joints']) == 15
    assert {a['name'] for a in doc['animations']} == {'Walk', 'Run', 'Crawl', 'Swipe', 'Slam', 'Bite', 'Rake', 'Snap', 'Recoil', 'Stagger', 'Flinch', 'Fall', 'Buckle', 'Collapse', 'Idle', 'Rest'}

    def samples(index):
        accessor = doc['accessors'][index]
        assert accessor['componentType'] == 5126
        view = doc['bufferViews'][accessor['bufferView']]
        offset = 28 + length + view.get('byteOffset', 0) + accessor.get('byteOffset', 0)
        n = {'VEC3': 3, 'VEC4': 4, 'SCALAR': 1}[accessor['type']]
        stride = view.get('byteStride', 4*n)
        return [unpack_from('<' + 'f'*n, data, offset+i*stride) for i in range(accessor['count'])]

    attacks = {}
    for clip in doc['animations']:
        moving = set()
        for channel in clip['channels']:
            sampler = clip['samplers'][channel['sampler']]
            times = samples(sampler['input'])
            values = samples(sampler['output'])
            assert len(times) == len(values) and len(values) > 2
            assert times[0][0] == 0 and times[-1][0] > .4
            assert all(math.isfinite(c) for v in values for c in v)
            if clip['name'] not in ('Fall','Buckle','Collapse'):
                assert math.dist(values[0], values[-1]) < .0001, (path, clip['name'], channel)
            else:
                assert math.dist(values[-2],values[-1]) < .0001, (path,clip['name'],channel)
                if channel['target']['path']=='translation' and doc['nodes'][channel['target']['node']]['name']=='Hips':
                    assert values[-1][1]<.32, (path,clip['name'],values[-1])
            target = channel['target']
            if target['path'] == 'rotation' and any(math.dist(v, values[0]) > .01 for v in values):
                moving.add(doc['nodes'][target['node']]['name'])
        assert {'Arm.L', 'Arm.R', 'Thigh.L', 'Thigh.R', 'Head', 'Spine'} <= moving, moving
        if clip['name'] in ('Swipe','Slam','Bite','Rake','Snap'):
            # Compare the entire upper body at contact and during wind-up.
            keys = []
            for channel in clip['channels']:
                target = channel['target']
                joint = doc['nodes'][target['node']]['name']
                if target['path']=='rotation' and joint in ('Spine','Head','Arm.R','Arm.L','Forearm.R','Forearm.L'):
                    poses = samples(clip['samplers'][channel['sampler']]['output'])
                    keys.append((joint,tuple(round(x,3) for i in (8,14,19) for x in poses[i])))
            attacks[clip['name']] = tuple(sorted(keys))
            assert len(times)==31 and abs(times[14][0]-14/30)<1e-5
        print(path.stem, clip['name'], round(times[-1][0], 3), 'seconds')


    return attacks

if __name__ == '__main__':
    library = {}
    for name in ('Shiver', 'Haze', 'Chime', 'Shroud', 'Murk', 'MunicipalPatrol', 'MetropolitanResponse', 'RuralGuard'):
        library[name] = check_model(Path(__file__).parent/'zombies'/(name+'.glb'))
    for name in ('MunicipalPatrol','MetropolitanResponse','RuralGuard'):
        for attack, signature in library[name].items():
            assert signature and all(signature != other[attack] for key,other in library.items() if key != name), (name,attack)
