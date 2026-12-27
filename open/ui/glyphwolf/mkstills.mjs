import fs from 'node:fs';import {execSync} from 'node:child_process';
fs.mkdirSync('page/img',{recursive:true});
for(const p of ['rb','m1','m2','xx']){const d=(await import('./proposals/'+p+'.js')).default;
 const live=p==='xx'?'play\nwait 1500\nshot live':'play\nwait 3300\nshot live';
 [['live',live],...d.stills.map((s,i)=>['s'+(i+1),s[1]+'\nshot s'+(i+1)])].forEach(([n,s])=>{fs.writeFileSync('/tmp/q.txt',s);execSync(`node shot.js ${p} /tmp/q.txt /tmp/still_${p}`);fs.copyFileSync(`/tmp/still_${p}/${n}.png`,`page/img/${p}-${n}.png`)});}
