# 천 계산만 따로 (부위마다 창을 나눠 동시에 돌린다): blender -b --factory-startup -P tools/piece/drape.py -- <작업 폴더> <cloak|cape|robe|hood>
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np
import cloth

work, names = sys.argv[sys.argv.index('--') + 1], sys.argv[sys.argv.index('--') + 2:]
os.makedirs(work, exist_ok=True)
for name in names:
    t = time.time()
    cloth.clear()
    p = getattr(cloth, name)()
    np.save(os.path.join(work, name + '.npy'), p)
    print('DRAPE', name, p.shape, round(time.time() - t, 1), 's', p.reshape(-1, 3).min(0).round(3), p.reshape(-1, 3).max(0).round(3), flush=True)
    if os.environ.get('SHOW'):
        for o in list(bpy.data.objects):
            bpy.data.objects.remove(o)
        nv, nu, _ = p.shape
        cloth.preview({name: (p.reshape(-1, 3), cloth.grid_faces(nu, nv), (.25, .05, .07), .7, 0)}, os.path.join(os.environ['SHOW'], name), [((1.2, 1.9, 3.0), (0, .6, 0), 85), ((-.8, 2.2, -2.8), (0, .6, 0), 85)], 400, 10)
