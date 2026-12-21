"""Open reproduction set limit_controls9 (orchestrator, 2026-12-21, round rI).
Built with the generator's own recipes (make_battery_v3.py) at a fresh seed, classes P5 and N2
only, 2 draws per recipe, so the closed_v4 P5 / N2 verdicts can be reproduced on open scenes.
Seed 23771 is not used by any closed or blind set."""
import sys, shutil
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'battery_v3')); sys.path.insert(0, str(HERE))
import make_battery_v3 as V3
OUT = HERE.parent / 'F21' / 'limit_controls9'
V3.CLASSES_V3 = ['P5', 'N2']
V3.RECIPES = dict(V3.RECIPES)
V3.RECIPES['P5'] = V3.RECIPES['P5'] * 2
V3.RECIPES['N2'] = V3.RECIPES['N2'] * 1
V3.SETS['_open9'] = {'seed': 23771, 'tag': 'o9', 'exclude': ['closed_v4', 'final_blind4']}
V3.write_set('_open9')
src = V3.HERE / '_open9'
if OUT.exists():
    shutil.rmtree(OUT)
shutil.move(str(src), str(OUT))
print('moved to', OUT)
