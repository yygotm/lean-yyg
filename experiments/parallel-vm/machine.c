// VM for the finite substitution language. Direct access only to plain
// data records. Constructors and nontrivial variable lifts stay in the kernel.
#include "machine.h"
#include "tape.inc"
#include <string.h>
#include <stdlib.h>

Word execute_tape(Machine *v,Frame *stack,Word id,Word depth) {
    Word cut=0, sp=0, value=0, pc;
    for (;;) {
        Word node[4];
        memcpy(node,v->terms+(size_t)id*16,16);
        if (((node[0]>>4)&0x7ffffffu)<=cut) {
            value=id;
        } else {
            pc=entry[node[0]&15];
            if (!pc) abort();
            Word slot=0;
            if (tape[pc]!=8) {
                // Same direct map and stamp as the reference batch cache.
                slot=((id*2654435761u)^((cut*2)*2246822519u))>>20;
                Word row[4];
                memcpy(row,v->cache+16*slot,16);
                if (row[0]==v->stamp && row[1]==id && row[2]==2*cut) {
                    ++*v->hits;
                    value=row[3];
                    goto deliver;
                }
            }
            if (depth+sp>=1024 || *v->fuel<=v->floor) v->slow_step(v->host,depth+sp);
            else --*v->fuel;
            if (tape[pc]==8) {
                Word offset=node[1]-cut;
                if (offset<v->n) {
                    Word replacement=v->values[v->n-1-offset];
                    Word header;
                    memcpy(&header,v->terms+16*(size_t)replacement,4);
                    if (!cut || !(header&0x7ffffff0u)) value=replacement;
                    else value=v->variable(v->host,node[1],cut,depth+sp);
                } else value=v->variable(v->host,node[1],cut,depth+sp);
            } else {
                Frame *f=&stack[sp++];
                memcpy(f->p,node,16);
                f->id=id; f->cut=cut; f->slot=slot; f->pc=pc;
                goto dispatch;
            }
        }
deliver:
        if (!sp) return value;
        {
            Frame *f=&stack[sp-1];
            f->p[tape[f->pc++]&3]=value;
        }
dispatch:
        {
            Frame *f=&stack[sp-1];
            unsigned char ins=tape[f->pc];
            if (ins==9) {
                value=v->construct(v->host,f->id,f->p[1],f->p[2],f->p[3]);
                Word row[4]={v->stamp,f->id,2*f->cut,value};
                memcpy(v->cache+16*f->slot,row,16);
                --sp;
                goto deliver;
            }
            id=f->p[ins&3];
            cut=f->cut+(ins>>2);
        }
    }
}
