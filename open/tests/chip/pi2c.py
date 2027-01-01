#!/usr/bin/env python3
"""FM-1 assembly text (clang -S) -> C that runs on the PC on a memory of its own and counts instructions and
cycles (costs: one instruction each, measured on a real FM-1, fm1-dock's cycles probes, MIT/GPL sources named in the notes).
An instruction marked # goes out together with the next one: it reads what was there before."""
import re,sys
out=sys.argv[1]; files=sys.argv[2:]
CARRY=any('+ c' in open(f).read() for f in files)
data=[]; syms={}; funcs={}; 
def clean(l):
    q=False;r=''
    i=0
    while i<len(l):
        c=l[i]
        if c=='"' and l[i-1]!='\\': q=not q
        if c==';' and not q: break
        r+=c;i+=1
    return r.rstrip()
mem=bytearray(64); reloc=[]
def align(n):
    while len(mem)%n: mem.append(0)
for fi,fn in enumerate(files):
    loc={}
    text=False; cur=None; pend=None; tab=None
    src=open(fn).read().split('\n')
    glob={m.group(1) for l in src for m in [re.match(r'\t\.globl\t(\S+)',l)] if m}
    comm={m.group(1) for l in src for m in [re.match(r'\t\.comm\t([^,]+)',l)] if m}; local={m.group(1) for l in src for m in [re.match(r'\t\.local\t(\S+)',l)] if m}
    alls={m.group(1) for l in src for m in [re.match(r'([A-Za-z_][\w.]*):',l)] if m}
    statics=(alls-glob)|local
    L=(lambda st,fi: lambda n: n if not n.startswith('.L') and n not in st else 'f%d_%s'%(fi,n))(statics,fi)
    for l0 in src:
        l=clean(l0)
        if not l.strip(): continue
        m=re.match(r'(\S+):$',l)
        if m:
            n=m.group(1)
            if n.startswith('.GJTIE'): continue
            if n.startswith('.GJTI'):
                tab=[]; cur['tabs'].append((n,tab)); continue
            if n.startswith('.LBB') or n.startswith(('.Lmix','.Ltx')): cur['b'].append(('L',n)); continue
            if n.startswith('.Ltmp') and cur is not None and ('I','rep '+n) in [(k_,s_.rsplit(' ',1)[0]) for k_,s_ in cur['b'] if s_.startswith('rep ')]: cur['b'].append(('I','}')); continue
            if n.startswith('.Lfunc') or n.startswith('.Ltmp'): continue
            if text:
                cur={'n':L(n),'b':[],'fi':fi,'tabs':[]}; funcs[cur['n']]=cur; cur['L']=L
            else: align(4); syms[L(n)]=len(mem)
            continue
        s=l.strip()
        if s.startswith('.'):
            d,_,a=s.partition('\t'); a=a.strip()
            if d=='.text' : text=True
            elif d=='.section': text='.text' in a
            elif d=='.data' or d=='.bss': text=False
            elif d=='.p2align' and not text: align(1<<int(a.split(',')[0]))
            elif d=='.comm':
                n,sz,al=a.split(','); align(int(al)); syms[L(n)]=len(mem); mem.extend(bytes(int(sz)))
            elif d in('.short','.byte') and text:
                tab.append(re.match(r'\((\.LBB\w+)-',a).group(1))
            elif text: pass
            elif d in('.asciz','.ascii'):
                b=eval('b'+a); mem.extend(b+(b'\0' if d=='.asciz' else b''))
            elif d=='.byte': mem.append(int(a)&255)
            elif d=='.short': mem.extend((int(a)&65535).to_bytes(2,'little'))
            elif d=='.zero': mem.extend(bytes([int((a.split(',')+['0'])[1])&255])*int(a.split(',')[0]))
            elif d=='.long':
                a=re.sub(r'^\((\S+)\+(\d+)\)\+(\d+)$',lambda m:'%s+%d'%(m[1],int(m[2])+int(m[3])),a)
                if re.match(r'-?\d+$',a): mem.extend((int(a)&0xffffffff).to_bytes(4,'little'))
                else:
                    q_=re.match(r'\(?(.*?)(?:\+(\d+))?\)?$',a); reloc.append((len(mem),L(q_.group(1)),int(q_.group(2) or 0))); mem.extend(bytes(4))
            continue
        if s=='dummy': continue
        cur['b'].append(('I',s))
allsym=lambda f,n: f['L'](n)
R=r'r(\d+)'
def num(x):
    v=int(x,0); return '0x%xu'%(v&0xffffffff)
CMPF={'<':'(a<b)','>':'(a>b)','<=':'(a<=b)','>=':'(a>=b)','==':'(a==b)','!=':'(a!=b)','u<=':'!(a>b)','u>=':'!(a<b)','u<':'!(a>=b)','u>':'!(a<=b)','u!=':'!(a==b)','u==':'!(a<b||a>b)'}
def val(x):
    m=re.match(R+'$',x); return 'r[%s]'%m.group(1) if m else num(x)
def cond(k,c):
    m=re.match(r'\((r\d+) & (\(.*?\)|\S+)\) (==|!=) (\S+)$',c)
    if m:
        q=m.group(2); mm=re.match(r'\((\S+) << (r\d+)\)',q)
        q='(%s<<(%s&31))'%(num(mm.group(1)),val(mm.group(2))) if mm else val(q)
        return '((%s & %s) %s %s)'%(val(m.group(1)),q,m.group(3),val(m.group(4)))
    m=re.match(r'(r\d+) (\S+) (\S+)$',c); a,o,b=m.groups()
    if k=='iff': return '({float a=F(%s),b=F(%s); %s;})'%(val(a),val(b),CMPF[o])
    if k=='ifs': return '((int32_t)%s %s (int32_t)%s)'%(val(a),o,val(b))
    return '(%s %s %s)'%(val(a),o,val(b))
def regs(x):
    o=[]
    for t in x.split(','):
        t=t.strip()
        m=re.match(r'r(\d+)-r(\d+)$',t)
        if m: o+=list(range(int(m.group(2)),int(m.group(1))+1))
        elif re.match(R+'$',t): o.append(int(t[1:]))
        else: o.append(t)
    return o
def addr(a):                                   # -> (address expr, pre statement, post statement)
    a=a.strip()
    m=re.match(r'(r\d+|sp)$',a)
    if m: return ('sp' if a=='sp' else val(a)),'',''
    m=re.match(r'(r\d+|sp)\+(-?\w+)$',a)
    if m: b='sp' if a.startswith('sp') else val(m.group(1))
    if m and not m.group(2).startswith('r'): return '%s+%s'%(b,num(m.group(2))),'',''
    m=re.match(r'(r\d+)\+(r\d+)$',a)
    if m: return '%s+%s'%(val(m.group(1)),val(m.group(2))),'',''
    m=re.match(r'(r\d+)\+(r\d+)<<(\d)$',a)
    if m: return '%s+(%s<<%s)'%(val(m.group(1)),val(m.group(2)),m.group(3)),'',''
    m=re.match(r'\+\+(r\d+)=(\S+)$',a)
    if m: return val(m.group(1)),'%s+=%s;'%(val(m.group(1)),val(m.group(2))),''
    m=re.match(r'(r\d+)\+\+=(\S+)$',a)
    if m: return val(m.group(1)),'','%s+=%s;'%(val(m.group(1)),val(m.group(2)))
    raise Exception('addr '+a)
def ins(f,s):
    """-> list of (pre, dst, expr) or raw C, cost"""
    if s=='nop': return ('raw',''),5
    P=lambda h,l:'((uint64_t)r[%s]<<32|r[%s])'%(h,l)
    m=re.match(r'r(\d+)_r(\d+) (=|\+=|-=) (r\d+) \* (r\d+) \((s|u)\)$',s)
    if m:
        h,l,o,a,b,g=m.groups(); t='(uint64_t)((int64_t)(int32_t)%s*(int32_t)%s)'%(val(a),val(b)) if g=='s' else '(uint64_t)%s*%s'%(val(a),val(b))
        e=t if o=='=' else P(h,l)+o[0]+t; return ('raw','{uint64_t p_=%s; r[%s]=p_>>32; r[%s]=p_;}'%(e,h,l)),15
    m=re.match(r'(r\d+) = r(\d+)_r(\d+) >> (\d+) \(s\)$',s)
    if m: return ('set',val(m.group(1)),'({int64_t p_=(int64_t)%s>>%s; (uint32_t)(p_>2147483647?2147483647:p_<-2147483648LL?-2147483648LL:p_);})'%(P(m.group(2),m.group(3)),m.group(4))),5
    m=re.match(r'r(\d+)_r(\d+) (<<|>>|>>>)= (\d+)$',s)
    if m:
        h,l,o,k=m.groups(); return ('raw','{uint64_t p_=(uint64_t)(%s%s%s%s); r[%s]=p_>>32; r[%s]=p_;}'%('(int64_t)' if o=='>>>' else '',P(h,l),o[:2],k,h,l)),5
    m=re.match(r'(r\d+) = (r\d+) \+ (r\d+) \+ c$',s)
    if m: return ('set',val(m.group(1)),'%s + %s + CY'%(val(m.group(2)),val(m.group(3)))),5
    m=re.match(r'(r\d+) = (r\d+) \+ (r\d+)$',s)
    if m and CARRY: return ('set',val(m.group(1)),'({uint64_t p_=(uint64_t)%s+%s; CY=p_>>32; (uint32_t)p_;})'%(val(m.group(2)),val(m.group(3)))),5
    m=re.match(r'(r\d+) = ftoi\((r\d+)\) \(even\)$',s)
    if m: return ('set',val(m.group(1)),'(uint32_t)FTE(F(%s))'%val(m.group(2))),9
    m=re.match(r'(r\d+) = (r\d+) / (r\d+) \((s|u)\)$',s)
    if m: d_,a_,b_,g_=m.groups(); t_='(int32_t)' if g_=='s' else ''; return ('set',val(d_),'(uint32_t)(%s%s / %s%s)'%(t_,val(a_),t_,val(b_))),50
    m=re.match(r'r(\d+)_r(\d+) \+= r(\d+)\.(h|l),r(\d+)\.(h|l) \*\|\* r(\d+)\.(h|l),r(\d+)\.(h|l) \(ssat\)$',s)
    if m:
        h,l,a,ah,b,bh,c,ch,d,dh=m.groups()
        return ('raw','{uint32_t h_=MACS(r[%s],H%s(r[%s]),H%s(r[%s])),l_=MACS(r[%s],H%s(r[%s]),H%s(r[%s])); r[%s]=h_;r[%s]=l_;}'%(h,ah,a,ch,c,l,bh,b,dh,d,h,l)),15
    m=re.match(r'r(\d+) \+= r(\d+)\.(h|l) \* r(\d+)\.(h|l) \(ssat\)$',s)
    if m:
        d,a,ah,b,bh=m.groups(); return ('set','r[%s]'%d,'MACS(r[%s],H%s(r[%s]),H%s(r[%s]))'%(d,ah,a,bh,b)),15
    m=re.match(r'(r\d+) = sat16\((r\d+)\) \(s\)$',s)
    if m: return ('set',val(m.group(1)),'SAT16(%s)'%val(m.group(2))),5
    m=re.match(r'\[--sp\] = \{(.*)\}$',s)
    if m:
        g=[x for x in regs(m.group(1))]; n=len(g); k=[x for x in g if isinstance(x,int)]
        return ('raw','sp-=%d; '%(4*n)+' '.join('W(sp+%d,r[%d]);'%(4*i,x) for i,x in enumerate(sorted(k)))),10+8*n
    m=re.match(r'\{(.*)\} = \[sp\+\+\]$',s)
    if m:
        g=regs(m.group(1)); n=len(g); k=[x for x in g if isinstance(x,int)]
        return ('raw',' '.join('r[%d]=RD(sp+%d);'%(x,4*i) for i,x in enumerate(sorted(k)))+' sp+=%d;'%(4*n)+(' return;' if 'pc' in g else '')),10+8*n+(40 if 'pc' in g else 0)
    if s=='rts': return ('raw','return;'),40
    m=re.match(r'\{(.*)\} = \[(r\d+|sp)\+\]$',s)
    if m:
        g=regs(m.group(1)); g=sorted(g); b='sp' if m.group(2)=='sp' else val(m.group(2))
        return ('raw','{uint32_t a_=%s; '%b+' '.join('r[%d]=RD(a_+%d);'%(x,4*i) for i,x in enumerate(g))+'}'),10*len(g)
    m=re.match(r'\{(.*)\} = \[-(r\d+)\]$',s)
    if m:
        g=sorted(regs(m.group(1))); return ('raw','{uint32_t a_=%s-%d; '%(val(m.group(2)),4*len(g))+' '.join('r[%d]=RD(a_+%d);'%(x,4*i) for i,x in enumerate(g))+'}'),10*len(g)
    m=re.match(r'\[-(r\d+)\] = \{(.*)\}$',s)
    if m:
        g=sorted(regs(m.group(2))); return ('raw','{uint32_t a_=%s-%d; '%(val(m.group(1)),4*len(g))+' '.join('W(a_+%d,r[%d]);'%(4*i,x) for i,x in enumerate(g))+'}'),11*len(g)
    m=re.match(r'(r\d+) <= insert\((r\d+), p:(\d+), l:(\d+)\)$',s)
    if m:
        d,a,p,l=m.groups(); k=((1<<int(l))-1)<<int(p); d=val(d); return ('set',d,'(%s&%du) | ((%s<<%s)&%du)'%(d,~k&0xffffffff,val(a),p,k)),5
    m=re.match(r'\[(r\d+|sp)\+\] = \{(.*)\}$',s)
    if m:
        g=sorted(regs(m.group(2))); b='sp' if m.group(1)=='sp' else val(m.group(1))
        return ('raw',' '.join('W(%s+%d,r[%d]);'%(b,4*i,x) for i,x in enumerate(g))),11*len(g)
    m=re.match(r'call \[?(r\d+)\]?$',s)
    if m: return ('raw','CALLR(%s);'%val(m.group(1))),40
    m=re.match(r'\[(.*?)\] (\+|-|\||&|\^)= (~?)\(?1 << (r\d+)\)?$',s)
    if m:
        a,pre,post=addr(m.group(1)); return ('raw','{uint32_t a_=%s; W(a_,RD(a_) %s %s(1u<<(%s&31)));}'%(a,m.group(2),m.group(3),val(m.group(4)))),21
    m=re.match(r'\[(.*?)\] (<<|>>>|>>)= (\S+)$',s)
    if m:
        a,pre,post=addr(m.group(1)); return ('raw','{uint32_t a_=%s; W(a_,%sRD(a_) %s %s);}'%(a,'(int32_t)' if m.group(2)=='>>>' else '',m.group(2)[:2],val(m.group(3)))),21
    m=re.match(r'(r\d+) = (r\d+) ([&|^]) (~?)\(1 << (r\d+)\)$',s)
    if m: return ('set',val(m.group(1)),'%s %s %s(1u<<(%s&31))'%(val(m.group(2)),m.group(3),m.group(4),val(m.group(5)))),5
    m=re.match(r'(r\d+) = (abs|rev8)\((r\d+)\)$',s)
    if m: return ('set',val(m.group(1)),('({int32_t a_=%s; (uint32_t)(a_<0?-(uint32_t)a_:a_);})' if m.group(2)=='abs' else '__builtin_bswap32(%s)')%val(m.group(3))),5
    m=re.match(r'r(\d+)_r(\d+) = r(\d+)_r(\d+) / (r\d+) \(u\)$',s)
    if m:
        h,l,a_,b_,c_=m.groups(); return ('raw','{uint64_t p_=(((uint64_t)r[%s]<<32)|r[%s])/%s; r[%s]=p_>>32; r[%s]=p_;}'%(a_,b_,val(c_),h,l)),50
    m=re.match(r'(r\d+) = (r\d+) & ~(r\d+)$',s)
    if m: return ('set',val(m.group(1)),'%s & ~%s'%(val(m.group(2)),val(m.group(3)))),5
    m=re.match(r'(r\d+) = (r\d+) <> (\d+)$',s)
    if m: return ('set',val(m.group(1)),'(%s>>%s)|(%s<<%d)'%(val(m.group(2)),m.group(3),val(m.group(2)),32-int(m.group(3)))),5
    m=re.match(r'\[(.*?)\] (\+|-|\||&|\^)= (~?)(\S+)$',s)
    if m:
        a,pre,post=addr(m.group(1)); return ('raw','{uint32_t a_=%s; W(a_,RD(a_) %s %s%s);}'%(a,m.group(2),m.group(3),val(m.group(4)))),21
    m=re.match(r'r(\d+)_r(\d+) = r(\d+)_r(\d+)$',s)
    if m: a,b,c,d=m.groups(); return ('raw','{uint32_t h_=r[%s],l_=r[%s]; r[%s]=h_; r[%s]=l_;}'%(c,d,a,b)),5
    m=re.match(r'(r\d+) (<<|>>|>>>)= (\S+)$',s)
    if m: s='%s = %s %s %s'%(m.group(1),m.group(1),m.group(2),m.group(3))
    m=re.match(r'(r\d+) = (r\d+) \| \((\S+) << (r\d+)\)$',s)
    if m: return ('set',val(m.group(1)),'%s | (%s<<(%s&31))'%(val(m.group(2)),num(m.group(3)),val(m.group(4)))),5
    m=re.match(r'(r\d+) = ftou\((r\d+)\) \(trunc\)$',s)
    if m: return ('set',val(m.group(1)),'(uint32_t)(int64_t)F(%s)'%val(m.group(2))),9
    m=re.match(r'call (\S+)$',s)
    if m: return ('raw','C_%s();'%cn(allsym(f,m.group(1)))),40
    m=re.match(r'sp \+= (\S+)$',s)
    if m: return ('raw','sp+=%s;'%num(m.group(1))),5
    # stores
    m=re.match(r'([bhd]?)\[(.*?)\] = (.*)$',s)
    if m:
        a,pre,post=addr(m.group(2)); w=m.group(1); v=m.group(3)
        if w=='d':
            h,lo=re.match(r'r(\d+)_r(\d+)$',v).groups()
            return ('raw','%s W(%s,r[%s]); W(%s+4,r[%s]); %s'%(pre,a,lo,a,h,post)),22
        return ('raw','%s %s(%s,%s); %s'%(pre,{'':'W','b':'WB','h':'WH'}[w],a,val(v),post)),11
    m=re.match(r'(r\d+(?:_r\d+)?) = ([bhd]?)\[(.*?)\]\s*(\(.\))?$',s)
    if m:
        d,w,a,sg=m.groups(); a,pre,post=addr(a)
        if w=='d':
            h,lo=re.match(r'r(\d+)_r(\d+)$',d).groups()
            return ('raw','%s {uint32_t a_=%s; %s r[%s]=RD(a_); r[%s]=RD(a_+4);}'%(pre,a,post,lo,h)),20
        e={'':'RD(%s)','b(u)':'RB(%s)','b(s)':'(uint32_t)(int32_t)(int8_t)RB(%s)','h(u)':'RH(%s)','h(s)':'(uint32_t)(int32_t)(int16_t)RH(%s)'}[w+(sg or '')]%a
        if pre or post: return ('raw','{%s uint32_t v_=%s; %s %s=v_;}'%(pre,e,post,val(d))),10
        return ('set',val(d),e),10
    m=re.match(r'(r\d+) (\+|-|\*|/|&|\||\^)= (\S+)$',s)
    if m:
        d,o,b=m.groups(); return ('set',val(d),'%s %s %s'%(val(d),o,val(b))),15 if o=='*' else 5
    m=re.match(r'r(\d+)_r(\d+) = (\S+)$',s)
    if m: v=int(m.group(3),0); return ('raw','r[%s]=%su; r[%s]=%su;'%(m.group(2),v&0xffffffff,m.group(1),(v>>32)&0xffffffff)),5
    s=re.sub(r'= \(((?!r\d+ )[A-Za-z_.][\w.]*) \+ (\d+)\)$',r'= \1+\2',s)
    m=re.match(r'(r\d+) = (.*)$',s)
    d,e=m.groups(); e=e.strip(); d=val(d)
    m=re.match(r'(r\d+) (\+|-|\*|/) (\S+) \(f\)$',e)
    if m:
        a,o,b=m.groups(); return ('set',d,'U(F(%s) %s F(%s))'%(val(a),o,val(b))),21 if o=='/' else 11
    m=re.match(r'ftoi\((r\d+)\) \(trunc\)$',e)
    if m: return ('set',d,'(uint32_t)FTI(F(%s))'%val(m.group(1))),9
    if e=='cnum': return ('set',d,'0u'),5            # (one core here)
    m=re.match(r'itof\((r\d+)\)$',e)
    if m: return ('set',d,'U((float)(int32_t)%s)'%val(m.group(1))),9
    m=re.match(r'utof\((r\d+)\)$',e)
    if m: return ('set',d,'U((float)%s)'%val(m.group(1))),9
    m=re.match(r'sextra\((r\d+), p:(\d+), l:(\d+)\)$',e)
    if m: return ('set',d,'(uint32_t)((int32_t)(%s<<%d)>>%d)'%(val(m.group(1)),32-int(m.group(2))-int(m.group(3)),32-int(m.group(3)))),5
    m=re.match(r'uextra\((r\d+), p:(\d+), l:(\d+)\)$',e)
    if m: return ('set',d,'(%s>>%s)&((1u<<%s)-1u)'%(val(m.group(1)),m.group(2),m.group(3))),5
    m=re.match(r'(s|f|u)(max|min)\((r\d+), (\S+)\)$',e)
    if m:
        k,o,a,b=m.groups(); c='>' if o=='max' else '<'; g={'s':'(int32_t)%s','f':'F(%s)','u':'%s'}[k]
        return ('set',d,'%s %s %s ? %s : %s'%(g%val(a),c,g%val(b),val(a),val(b))),11 if k=='f' else 5
    m=re.match(r'(r\d+)\.(b|l)(\d?) \(u\)$',e)
    if m: return ('set',d,'(%s>>%d)&%s'%(val(m.group(1)),8*int(m.group(3) or 0),'255u' if m.group(2)=='b' else '65535u')),5
    e=e.replace('.b0 (s)','.b (s)')
    m=re.match(r'(r\d+)\.(b|l) \(s\)$',e)
    if m: return ('set',d,'(uint32_t)(int32_t)(int%d_t)%s'%(8 if m.group(2)=='b' else 16,val(m.group(1)))),5
    m=re.match(r'sp \+ (\S+)$',e)
    if m: return ('set',d,'sp+%s'%num(m.group(1))),5
    m=re.match(r'([~-])(r\d+)$',e)
    if m: return ('set',d,'%s%s'%(m.group(1),val(m.group(2)))),5
    if e=='sp': return ('set',d,'sp'),5
    m=re.match(r'(r\d+) & \((\S+) << (r\d+)\)$',e)
    if m: return ('set',d,'%s & (%s<<(%s&31))'%(val(m.group(1)),num(m.group(2)),val(m.group(3)))),5
    m=re.match(r'(r\d+) (>>>|>>|<<) (\S+)$',e)
    if m:
        a,o,b=m.groups(); b=val(b)
        return ('set',d,'(uint32_t)((int32_t)%s >> (%s&31))'%(val(a),b) if o=='>>>' else '%s %s (%s&31)'%(val(a),o,b)),5
    m=re.match(r'(r\d+|-?\w+) (\+|-|\*|/|&|\||\^) (\S+)$',e)
    if m:
        a,o,b=m.groups(); return ('set',d,'%s %s %s'%(val(a),o,val(b))),15 if o=='*' else 5
    if re.match(r'(r\d+)$',e): return ('set',d,val(e)),5
    if re.match(r"-?(0x[0-9A-Fa-f]+|\d+)$",e):
        v=int(e,0); v=v-(1<<32) if v>=1<<31 else v
        return ('set',d,num(e)),5 if -32768<=v<32768 or (v&0xffffffff) in EASY else 9
    if re.match(r'[A-Za-z_.][\w.]*$',e):
        return ('set',d,'S_%s'%cn(allsym(f,e))),9
    m=re.match(r'([A-Za-z_.][\w.]*)\+(\d+)$',e)
    if m: return ('set',d,'S_%s+%su'%(cn(allsym(f,m.group(1))),m.group(2))),9
    raise Exception('ins '+s)
EASY={(i<<k)&0xffffffff for i in range(256) for k in range(24)}
def rc(s,c):
    """clock cycles x 8 of one instruction: pi32v2-isa docs/LLVM.md and hw/ (measured on an FM-1 and an SMK-37), MIT-0/CC0"""
    if 'copex' in s: return 144
    if s.startswith('call') : return 90
    if s=='rts': return 60
    if '[--sp]' in s or '[sp++]' in s: return c//10*0+ (c-10 if c<100 else c)*12//8+16
    if '(f)' in s: return 32 if ' / ' in s else 16
    if 'itof' in s or 'utof' in s or 'ftoi' in s or 'ftou' in s: return 16
    if '*|*' in s or 'ssat' in s: return 16
    if re.search(r' \* | \*= ',s): return 16
    if re.search(r'^r\d+ = .* / |/= ',s): return 80
    if re.match(r'd?\[.*\] = \{|\{.*\} = ',s): return 16*max(1,c//10)
    if re.match(r'(r\S+) = [bh]?\[',s): return 16
    if re.match(r'r\S+ = d\[',s): return 32
    if re.match(r'd\[',s): return 28
    if re.match(r'[bh]?\[.*\] [-+|&]= ',s): return 32
    if re.match(r'[bh]?\[',s): return 14
    if c==9: return 12
    return 8
def wait(T,pos,s):
    """cycles x 8 lost because this instruction uses a result too soon; T: reg -> (kind, position)"""
    w=0; ad=set(re.findall(r'\br(\d+)',' '.join(re.findall(r'\[(.*?)\]',s)))); 
    m=re.match(r'(?:r\d+(?:_r\d+)?|\{.*?\}) = (.*)$',s); src=m.group(1) if m else s; al=set(re.findall(r'\br(\d+)',src))-ad
    for r_ in ad|al:
        if r_ not in T: continue
        k,p=T[r_]; n={'ld':(1,3),'im':(1,3),'alu':(0,2),'f':(0,2)}[k][1 if r_ in ad else 0]-(pos-p-1)
        w=max(w,n)
    return 8*w
def note(T,pos,s):
    m=re.match(r'\{(.*)\} = ',s)
    d=[str(x) for x in regs(m.group(1))] if m else re.findall(r'r(\d+)',re.match(r'(r\d+(?:_r\d+)?) ',s).group(1)) if re.match(r'r\d+(_r\d+)? ',s) else []
    k='f' if '(f)' in s or 'itof' in s or 'ftoi' in s else 'ld' if re.search(r'= [bhd]?\[',s) else 'im' if re.search(r' \* | \*= |ssat|smax|smin',s) else 'alu'
    for x in d: T[x]=(k,pos)
def cn(n): return re.sub(r'\W','_',n)
import os
PROF=os.environ.get('PROF'); PL=[]
def prof(n,l):
    if not PROF: return ''
    PL.append(n+' '+l); return ' PR(%d);'%(len(PL)-1)
C=['#include <stdio.h>\n#include <math.h>\n#include "pi.h"\nstatic uint32_t CY; static inline int32_t FTE(float f){return f>=2147483648.f?2147483647:f<=-2147483648.f?(int32_t)0x80000000:(int32_t)lrintf(f);}']; used=set()
body=[]; BAD=set(); REP=[0]
for n,f in funcs.items():
    o=['void C_%s(void){'%cn(n)]; tabs=list(f['tabs']); ti=0; ti_n={}
    pos=[i for i,(k,s) in enumerate(f['b']) if k=='L']
    lab={s:i for i,(k,s) in enumerate(f['b']) if k=='L'}
    o.append(prof(n,'start')); hold=None; prevpar=False; ln='static uint32_t *cc=0;'
    for i,(k,s) in enumerate(f['b']):
        if i==0: T={}; pos=0; pc_=0
        if k=='L': o.append('%s:;'%cn(s)+prof(n,s)); T={}; continue
        par=s.endswith('#'); s=s.rstrip('#').strip()
        def emit(c,cost,n=1):
            global hold
            o.append('N+=%d;Y+=%d; %s'%(n,cost,c))
        post=''; post_par=bool(prevpar); prevpar=par
        if hold: post=hold; hold=None
        if s=='}': o.append(post+('}}' if REP[0] else '}')); REP[0]=0; continue
        if s=='} else {': o.append('} else {'); continue
        m=re.match(r'rep (?:\.Ltmp\d+ )?(r\d+)(?: \{)?$',s)
        if m: emit('%s {int q_=%s&31; if(q_==0) abort(); %s=0; while(q_--){'%(post,val(m.group(1)),val(m.group(1))),8); T={}; REP[0]=1; continue
        m=re.match(r'(ifs|iff|if) \((.*)\) \{$',s)
        if m: emit('int c_%d=%s; %s if(c_%d){'%(i,cond(m.group(1),m.group(2)),post,i),16); continue
        m=re.match(r'if \(--(r\d+) != 0\) goto (\S+)$',s)
        if m:
            b=lab[m.group(2)]<i; emit('{int c_=(--%s!=0); %s if(c_){Y+=%d;B++;goto %s;}}'%(val(m.group(1)),post,(60 if b else 72)-8,cn(m.group(2))),8); continue
        m=re.match(r'(ifs|iff|if) \((.*)\) goto (\S+)$',s)
        if m:
            b=lab[m.group(3)]<i; emit('{int c_=%s; %s if(c_){Y+=%d;B++;goto %s;}}'%(cond(m.group(1),m.group(2)),post,(60 if b else 72)-8,cn(m.group(3))),8); continue
        m=re.match(r'goto (\S+)$',s)
        if m:
            t=m.group(1)
            if t in lab: emit('%s B++; goto %s;'%(post,cn(t)),60)
            else: emit('%s C_%s(); return;'%(post,cn(allsym(f,t))),60)
            continue
        m=re.match(r'tb([hb]) \[(r\d+)\]$',s)
        if m:
            t=tabs[ti][1]; ti+=1
            emit('%s switch(%s){%s default: abort();}'%(post,val(m.group(2)),' '.join('case %d: goto %s;'%(j*(2 if m.group(1)=='h' else 1),cn(x)) for j,x in enumerate(t))),90); continue
        try: r,c=ins(f,s)
        except Exception as e_: BAD.add(s); continue
        c=rc(s,c); pos+=0 if post_par else 1; T0=T if not post_par else TP; w_=wait(T0,pos,s); TP=dict(T); note(T,pos,s)
        if post_par: c=max(c,pc_)-pc_
        c+=w_; pc_=c if par else 0
        if '(f)' in s or 'itof' in s or 'ftoi' in s: o.append('FO+=%d;'%(4 if ' / ' in s else 2))
        if par:
            if r[0]=='set':
                emit('uint32_t t_%d=%s;'%(i,r[2]),c); o.append(post); hold='%s=t_%d;'%(r[1],i)
            elif re.match(r'r\d+_r\d+ = -?\w+$',s) and not re.match(r'r\d+_r\d+ = r\d',s): emit('',c); o.append(post); hold=r[1]
            elif re.match(r'r\d+_r\d+ = r\d+_r\d+$',s):
                a_,b_,c_,d_=re.findall(r'\d+',s); emit('uint32_t th_%d=r[%s],tl_%d=r[%s];'%(i,c_,i,d_),c); o.append(post); hold='r[%s]=th_%d;r[%s]=tl_%d;'%(a_,i,b_,i)
            elif 'return' in r[1] or 'C_' in r[1] or not re.search(r'r\[\d+\]\+?=[^=]',r[1]): emit(r[1]+post,c)
            else:
                emit('uint32_t o_%d[16],w_%d[16]; memcpy(o_%d,r,64); %s memcpy(w_%d,r,64); memcpy(r,o_%d,64);'%(i,i,i,r[1],i,i),c); o.append(post)
                hold='{int q_;for(q_=0;q_<16;q_++)if(w_%d[q_]!=o_%d[q_])r[q_]=w_%d[q_];}'%(i,i,i)
            continue
        if r[0]=='set':
            if post: emit('{uint32_t t_=%s; %s %s=t_;}'%(r[2],post,r[1]),c)
            else: emit('%s=%s;'%(r[1],r[2]),c)
        else:
            if post and ('r[' in post or 'w_' in post): emit(('%s %s' if not ('return' in r[1] or 'C_' in r[1]) else '%.0s'+post+' '+r[1].replace('%','%%')+'%.0s')%(r[1],post),c)
            else: emit(r[1],c)
    o.append('}'); body+=o
C+=['void C_%s(void);'%cn(n) for n in funcs]
C+=['#define S_%s %du'%(cn(n),v) for n,v in syms.items()]
C+=['#define S_%s %du'%(cn(n),0x40000000+i) for i,n in enumerate(funcs)]
C+=['static void (*const FT[])(void)={'+','.join('C_'+cn(n) for n in funcs)+'};','#define CALLR(x) FT[(x)-0x40000000u]()']
C.append('static const uint8_t IMG[]={%s};'%','.join(map(str,mem)))
if PROF: C+=['static uint64_t PT[%d],PC_[%d],py; static int pk; void PR(int k){PT[pk]+=Y-py;py=Y;pk=k;PC_[k]++;}'%(len(PL),len(PL)),'static const char*PN[]={%s};'%','.join('"%s"'%x for x in PL),'__attribute__((destructor)) static void pd(void){int i;FILE*f=fopen("prof.txt","w");for(i=0;i<%d;i++)fprintf(f,"%%.0f %%lld %%s\\n",PT[i]/8.,(long long)PC_[i],PN[i]);fclose(f);}'%len(PL)]
C+=body
C.append('void pi_load(void){memcpy(M,IMG,sizeof IMG);')
C+=['W(%d,S_%s+%du);'%(a,cn(n),o_) for a,n,o_ in reloc]+['HEAP=%d; sp=sizeof M-64;}'%((len(mem)+255)&~255)]
open(out,'w').write('\n'.join(C)+'\n')
if BAD: print('UNKNOWN',len(BAD)); print('\n'.join(sorted(BAD)[:60])); sys.exit(1)
