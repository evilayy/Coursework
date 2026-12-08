import requests, subprocess,time,json,sqlite3,os
from pathlib import Path
import argparse, tempfile, shutil
parser = argparse.ArgumentParser()
parser.add_argument("server", help="Path to compiled rest_server executable")
parser.add_argument("--port", default=18080, type=int)
parser.add_argument("--output", default="integration-results")
args = parser.parse_args()
server = str(Path(args.server).resolve())
work = tempfile.TemporaryDirectory()
p=Path(work.name); evidence=Path(args.output).resolve(); evidence.mkdir(exist_ok=True, parents=True)
log=open(evidence/'server.log','w'); s=subprocess.Popen([server,str(args.port)],cwd=p,stdout=log,stderr=log);base=f'http://127.0.0.1:{args.port}';api=base+'/api/v1.1';time.sleep(.7)
rows=[]
def req(m,path,t=None,d=None,expected=200,raw=None,check=None,label=None):
 h={'Authorization':'Bearer '+t} if t else {}; h['Content-Type']='application/json'
 r=requests.request(m,base+path if path=='/health' else api+path,headers=h,json=d,data=raw,timeout=5); body=r.json();ok=r.status_code==expected and (check(body) if check else True)
 rows.append(dict(label=label or path,method=m,path=path,expected=expected,actual=r.status_code,passed=bool(ok),response=({'role':body.get('role'),'token':'[redacted]'} if isinstance(body,dict) and 'token' in body else body)))
 return body
try:
 a=req('POST','/auth/login',d={'username':'admin1','password':'admin1'})['token'];u=req('POST','/auth/login',d={'username':'user1','password':'user1'})['token'];o=req('POST','/auth/login',d={'username':'owner1','password':'owner1'})['token']
 req('GET','/health');req('GET','/counters');req('GET','/history');req('POST','/auth/register',d={'username':'user1','password':'user1'},expected=409,check=lambda b:b['error']=='Username already exists',label='duplicate registration');req('POST','/auth/register',d={'username':'other','password':'other'});v=req('POST','/auth/login',d={'username':'other','password':'other'})['token']
 req('GET','/auth/profile',u);req('GET','/auth/users',expected=401);req('GET','/auth/users',u,expected=403);req('GET','/auth/users',a);req('GET','/admin/stats',expected=401);req('GET','/admin/stats',a,check=lambda b:all(x['datetime'] for x in b));req('GET','/admin/run-tests',a,check=lambda b:b['passed']==20);req('GET','/admin/run-tests',u,expected=403)
 req('PUT','/auth/users/password',u,{'username':'admin1','new_password':'admin1'},403);req('PUT','/auth/users/password',a,{'username':'owner1','new_password':'owner1'},403);req('PUT','/auth/users/password',a,{'username':'ghost','new_password':'testpass'},404);req('PUT','/auth/users/password',a,{'username':'other','new_password':'other'});req('DELETE','/auth/users',a,{'username':'owner1'},400)
 # Seed additional admin in isolated test DB to exercise role boundary, not a feature.
 with sqlite3.connect(p/'data/rest.db') as db: db.execute("INSERT INTO users(username,password,role) SELECT 'admin2',password,'admin' FROM users WHERE username='admin1'")
 req('DELETE','/auth/users',a,{'username':'admin2'},403);req('DELETE','/auth/users',o,{'username':'admin2'});req('POST','/works/calc',u,{'data':[1,2,2,3]});req('GET','/works/history',u,check=lambda b:len(b)==1 and 'mean' in b[0]['result']);req('GET','/works/history-individual',u,check=lambda b:b==[])
 for name,data,modes,f,kind in [('control',[1,2,2,3,4,4,5],[2,4],2,'bimodal'),('single',[1,2,2,3],[2],2,'unimodal'),('multi',[1,1,2,2,3,3,4],[1,2,3],2,'multimodal'),('distinct',[1,2,3],[],1,'no_mode'),('one',[7],[],1,'no_mode'),('max size',[0]*10000,[0],10000,'unimodal'),('negative fractions',[-1.5,-1.5,0],[-1.5],2,'unimodal')]:
  req('POST','/works/calc-individual',u,{'data':data},check=lambda b:b==dict(sample_size=len(data),modes=modes,max_frequency=f,mode_count=len(modes),distribution_type=kind),label=name)
 for name,data in [('empty',{'data':[]}),('missing',{}),('null',{'data':None}),('string',{'data':['1']}),('over limit',{'data':[0]*10001})]:req('POST','/works/calc-individual',u,data,400,check=lambda b:'error' in b,label=name)
 req('POST','/works/calc-individual',u,expected=400,raw='{"data":[1,]}',label='malformed JSON');req('POST','/works/calc-individual',d={'data':[1,1]},expected=401);req('GET','/works/history-individual',u,check=lambda b:len(b)==7 and all('modes' in x['result'] for x in b));req('GET','/works/history-individual',v,check=lambda b:b==[]);req('GET','/works/history',u,check=lambda b:len(b)==1);req('GET','/counters',check=lambda b:b['failed_validations']==6)
 req('GET','/admin/run-tests-individual',a,check=lambda b:b['passed']==20 and b['failed']==0);req('GET','/admin/run-tests-individual',o,check=lambda b:b['passed']==20);req('GET','/admin/run-tests-individual',u,expected=403);req('GET','/admin/run-tests-individual',expected=401);req('POST','/auth/refresh',u);req('POST','/auth/logout',u);req('GET','/auth/profile',u,expected=401);req('DELETE','/auth/users',a,{'username':'other'});
 (evidence/'integration.json').write_text(json.dumps(rows,ensure_ascii=False,indent=2));print('HTTP',sum(x['passed'] for x in rows),len(rows));print('Failures:',[x for x in rows if not x['passed']]);
 # actual curl request and browser screenshots
 (evidence/'curl_health.txt').write_text(subprocess.check_output(['curl','-sS','-i',base+'/health'],text=True))
finally:
 s.terminate();s.wait();log.close();work.cleanup()
if not all(x['passed'] for x in rows): raise SystemExit(1)
