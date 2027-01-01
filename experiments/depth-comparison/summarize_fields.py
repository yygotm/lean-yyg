"""Sum inclusive work for outermost Kernel::project requests without double counting."""
import sys
from collections import Counter

tags = ('other', 'projection', 'definition ending in projection of argument',
        'definition ending in other projection', 'definition calling definition',
        'definition calling nondefinition', 'definition with other tail', 'nondefinition')
def analyze(path):
    counts=Counter()
    for line in open(path):
        if not line.startswith('field '): continue
        delta,tag,outcome,calls,work,made=map(int,line.split()[1:])
        for key in (tag, 'all'):
            for stat,value in zip(('calls','work','made'),(calls,work,made)):
                counts[key,stat]+=value
            if outcome==1: counts[key,'selected']+=calls
            if outcome==2: counts[key,'interrupted']+=calls
    assert counts['all','work']>0
    print('major\tcalls\tselected\tinterrupted\twork\tcreated\twork_percent')
    for tag in [*range(len(tags)),'all']:
        print(tags[tag] if tag!='all' else tag,
              *(counts[tag,k] for k in ('calls','selected','interrupted','work','made')),
              round(100*counts[tag,'work']/counts['all','work'],3),sep='\t')
if __name__=='__main__': analyze(sys.argv[1])
