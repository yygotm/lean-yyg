"""Ayu's ahead-of-time whole-program specializer for Clang's named LLVM IR.

Input grammar is intentionally narrow. Unknown signatures and indirect calls
are not transformed. Each new function keeps the original ABI, EH and body.
The object-code generator may remove unused formals in these internal functions.
"""
import collections
import json
from pathlib import Path
import re
import sys

SYM = r'[-a-zA-Z$._0-9]+'
FUNCTION = re.compile(r'^define [^\n]*?@('+SYM+r')\([^\n]*\{\n.*?^}', re.M | re.S)
EDGE = re.compile(r'^  (?:%'+SYM+r' = )?(?:(?:tail|notail) )?(?:call|invoke) [^@\n"]*?@('+SYM+r')\(')
FORMAL = re.compile(r'^(i1|i8|i16|i32|i64) (?:noundef |zeroext |signext )*%([A-Za-z_][-a-zA-Z0-9._]*)$')
LITERAL = re.compile(r'^(i1|i8|i16|i32|i64) (?:noundef |zeroext |signext )*(true|false|[0-9]+)$')
PARAM = re.compile(r'^(i1|i8|i16|i32|i64) (?:noundef |zeroext |signext )*(%'+SYM+r')$')


def parameters(line, start):
    """Return top-level actuals, never guess through strings or exotic syntax."""
    depth, begin, args = 0, start, []
    for i in range(start, len(line)):
        c = line[i]
        if c in '"\\;':
            return None
        if c == ')' and not depth:
            return args + [line[begin:i].strip()]
        if c in '({[<':
            depth += 1
        if c in ')}]>':
            depth -= 1
            if depth < 0:
                return None
        if not depth and c == ',':
            args.append(line[begin:i].strip())
            begin = i+1
    return None


class Policy:
    def __init__(self, source):
        self.axes, self.budget, self.cap = {}, 0, 0
        for line in source.splitlines():
            spec = line.partition('#')[0].split()
            if not spec:
                continue
            if len(spec)==3 and spec[0]=='limit' and not self.cap:
                self.cap, self.budget = map(int, spec[1:])
                if not 1 <= self.cap <= 16 or not 1 <= self.budget <= 200000:
                    raise ValueError(line)
            elif len(spec)>=4 and spec[0]=='specialize':
                _, ty, field, *values = spec
                if (ty,field) in self.axes or not re.fullmatch(r'\*|[a-z_][a-z_0-9]*',field):
                    raise ValueError(line)
                for v in values:
                    if not LITERAL.fullmatch(ty+' '+v) or (ty=='i1') != (v in ('true','false')):
                        raise ValueError(line)
                self.axes[ty,field]=set(values)
            else:
                raise ValueError(line)
        if not self.axes or not self.cap:
            raise ValueError('missing compiler limits or rules')

    def allowed(self, ty, field):
        return self.axes.get((ty,field),self.axes.get((ty,'*'),set()))


def lower(source,policy):
    if 'ayu.spec.' in source or not re.search(r'^target triple = "x86_64-.*linux',source,re.M):
        raise ValueError("expected a fresh x86-64 Linux module")
    defs, targets, edges = {}, {}, {}
    for m in FUNCTION.finditer(source):
        name=m[1]
        if name in defs:
            raise ValueError('duplicate symbol')
        lines=m[0].splitlines()
        defs[name]=lines
        head=lines[0]
        if (not name.startswith(('_ZN5arena','_ZZN5arena','_ZNK5arena'))
                or not head.startswith('define linkonce_odr dso_local ')
                or '...' in head or 'blockaddress(@'+name+',' in source
                or 'musttail ' in m[0] or 'indirectbr ' in m[0]
                or not lines[1].startswith('entry:')):
            continue
        args=parameters(head,head.index('@'+name+'(')+len(name)+2)
        if args is None:
            continue
        slots={}
        for index,arg in enumerate(args):
            f=FORMAL.fullmatch(arg)
            if f and policy.allowed(*f.groups()):
                slots[index]=f.groups()
        if slots:
            targets[name]=(len(args),slots)

    # Parse each caller once. Flow is limited to exact SSA identities: a
    # phi, load, cast, arithmetic result or returned argument stays dynamic.
    for name, lines in defs.items():
        calls=[]
        for i,line in enumerate(lines):
            m=EDGE.match(line)
            if not m or m[1] not in targets:
                continue
            actual=parameters(line,m.end())
            arity,slots=targets[m[1]]
            if actual is None or len(actual)!=arity:
                continue
            facts=[]
            for index,(ty,field) in slots.items():
                token=LITERAL.fullmatch(actual[index]) or PARAM.fullmatch(actual[index])
                if token and token[1]==ty:
                    facts.append((index,ty,field,token[2]))
            if facts:
                calls.append((i,m.start(1),m.end(1),m[1],facts))
        edges[name]=calls

    versions={}
    nversions=collections.Counter()
    pending=collections.deque((f,()) for f in defs)
    rewritten={}
    extra=[]
    redirects=[]
    used=0
    while pending:
        name,context=pending.popleft()
        symbol=versions.get((name,context),name)
        body=defs[name].copy()
        bindings={'%'+field:(ty,value) for pos,ty,field,value in context}
        for i,left,right,callee,facts in edges[name]:
            key=[]
            for pos,ty,field,op in facts:
                if op.startswith('%'):
                    inherited=bindings.get(op)
                    if inherited is None or inherited[0]!=ty:
                        continue
                    op=inherited[1]
                if op in policy.allowed(ty,field):
                    key.append((pos,ty,field,op))
            if not key:
                continue
            k=(callee,tuple(key))
            if k not in versions:
                size=len(defs[callee])
                if nversions[callee]>=policy.cap or used+size>policy.budget:
                    continue
                used+=size
                nversions[callee]+=1
                versions[k]='ayu.spec.'+str(len(versions))
                pending.append(k)
            if body[i][left:right]!=callee:
                raise AssertionError('bad edge')
            body[i]=body[i][:left]+versions[k]+body[i][right:]
            redirects.append([symbol,i,versions[k]])
        if context:
            # Define the original SSA name in entry using an exact constant.
            # Do not replace substrings of other SSA names or debug strings.
            head=body[0].replace('define linkonce_odr dso_local ','define internal ',1)
            head=head.replace('@'+name+'(', '@'+symbol+'(',1)
            head=re.sub(r' comdat(?:\(\$[^)]*\))?', '',head)
            prologue=[]
            for _,ty,field,value in context:
                head,n=re.subn('%'+re.escape(field)+r'(?=[,)])','%ayu.spec.in.'+field,head)
                if n!=1:
                    raise ValueError((name,field,n))
                prologue.append(f'  %{field} = or {ty} {value}, 0')
            extra.append('\n'.join([head,body[1],*prologue,*body[2:]]))
        else:
            rewritten[name]='\n'.join(body)
    ir=FUNCTION.sub(lambda m:rewritten[m[1]],source)
    ir+='\n\n'+'\n\n'.join(extra)+'\n'
    report=dict(definitions=len(defs),eligible=len(targets),cloned_lines=used,
                calls=len(redirects),versions={v:[f,key] for (f,key),v in versions.items()},
                edges=redirects)
    return ir,report


if __name__=='__main__':
    if sys.platform!='linux':
        raise SystemExit("Linux only")
    rules,source,dest,log=map(Path,sys.argv[1:])
    output,report=lower(source.read_text(),Policy(rules.read_text()))
    if not report['calls']:
        raise ValueError("no specialization")
    dest.write_text(output)
    log.write_text(json.dumps(report,indent=2)+'\n')
    print('definitions',report['definitions'],'versions',len(report['versions']),
          'calls',report['calls'],'extra lines',report['cloned_lines'])
