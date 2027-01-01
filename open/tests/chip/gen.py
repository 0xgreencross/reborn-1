# gen.py N0 N1 DIR: random heavy songs: every part with inserts, sends, strips, knobs moving, notes at odd times
import random,sys
DT=9
for n in range(int(sys.argv[1]),int(sys.argv[2])):
    R=random.Random(n); o=['noise %d'%R.randrange(1,1<<30)]
    P=lambda t,v,i,x:o.append('param %d %d %d %d'%(t,v,i,x))
    val=lambda:R.choice([0,64,127,R.randrange(8),R.randrange(4),R.randrange(128),R.randrange(128),R.randrange(128)])
    def ins(v):
        for s in(0,6):
            P(5,v,s,(n+v*2+(s>0)+R.choice([0,0,7]))%33); P(5,v,s+1,R.choice([127,127,R.randrange(128)]))
            for i in range(2,6):P(5,v,s+i,val())
    for v in(5,6,7,8,10,11):
        if R.random()<.8: ins(v)
    for v in(2,3): P(4,v,0,R.randrange(9)); P(4,v,1,R.randrange(60,128)); [P(4,v,i,val()) for i in range(2,6)]
    for v in range(4):
        P(5,v,0,R.randrange(60,115))
        for i in(1,2,13,14,15): P(5,v,i,R.choice([0,0,90,R.randrange(128)]))
    for t,vs in((6,range(8)),(4,(0,1,4,5,6,7))):
        for v in vs:
            for i in range(16):
                if t==4 and v==0 and i in(0,): continue
                if R.random()<.45: P(t,v,i,R.choice([0,1,R.randrange(128),R.randrange(128)]))
    for t in(0,1):
        for v in range(12):
            for i in range(10):
                if R.random()<.3: P(t,v,i,val())
    for v in range(2):
        for i in range(16):
            if R.random()<.5: P(2,v,i,val())
        if n%3: P(2,v,DT,R.randrange(3)); P(2,v,DT-1,R.randrange(20,128)); P(2,v,0,R.randrange(80,128))
    o.append('usbrec %d'%R.randrange(2)); o.append('cpu2 %d'%R.randrange(2)); o.append('tap PLAY')
    for k in range(40):
        q=R.random()
        if q<.35: o.append('midi 9%X %02X %02X'%(R.choice([0,1,9,10]),R.randrange(24,60),R.randrange(1,128)))
        elif q<.75: P(5,R.choice([5,6,7,8,10,11]),R.choice([1,2,3,4,5,7,8,9,10,11]),val())
        elif q<.77: P(2,R.randrange(2),R.randrange(16),val()); o.append('midi 9%d %02X %02X'%(R.choice([1,2]),R.randrange(30,60),R.randrange(1,128)))
        elif q<.79: P(R.randrange(2),R.randrange(12),R.randrange(10),val())
        elif q<.8: P(5,R.choice([5,6,7,8]),R.choice([0,6]),R.randrange(33))
        else: P(R.choice([4,5,6]),R.randrange(8),R.randrange(1,16),val())
        o.append('wait %d'%R.randrange(3,70))
    open(sys.argv[3]+'/s%d.x0x'%n,'w').write('\n'.join(o)+'\n')
