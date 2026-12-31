# The guard of gates/259_film/MUST_HAVE.md. must_have.py navigation|engineering SCREENPLAY.md : every scene has a line "**Covers.** ID, ID".
import os,re,sys
def needed(film,f=None):
    here=os.path.dirname(os.path.abspath(__file__)); f=next(p for p in ([f] if f else [here+'/MUST_HAVE.md',here+'/../../gates/259_film/MUST_HAVE.md']) if os.path.exists(p)); k={'navigation':2,'engineering':3}[film]
    r=[[c.strip() for c in l.strip().strip('|').split('|')] for l in open(f) if re.match(r'\| [A-Z]+\d* \|',l) and not l.startswith('| ID ')]; return [c[0] for c in r if len(c)>k and c[k]=='yes']
def check(film,covers):
    miss=[i for i in needed(film) if i not in covers]
    if miss: sys.exit(f'NOT READY TO SHOW, the {film} film lacks: '+', '.join(miss))
    print(f'must-have: all {len(needed(film))} of the {film} film are there')
if __name__=='__main__': check(sys.argv[1],{i for l in re.findall(r'\*\*Covers\.\*\*(.+)',open(sys.argv[2]).read()) for i in re.findall(r'[A-Z]+\d*',l)})
