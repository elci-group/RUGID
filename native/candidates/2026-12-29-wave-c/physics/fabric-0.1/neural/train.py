# Original RUGID synthetic material training, no upstream checkpoint, examples or SMPL.
# Pinned Apache 2.0 NeDO network.py+state.py, reduced width and supervised native-gradient direction target.
import sys,pathlib,struct,math,json
import numpy as np
import torch
from nedo.nn.network import LearnedOptimizer,MeshGraph,node_features
from nedo.state import History
torch.set_num_threads(2)
torch.manual_seed(72199)
r=pathlib.Path(__file__).parent
b=(r/'synthetic.bin').read_bytes();samples,n,edges=struct.unpack_from('<III',b)
ix=12;e=np.frombuffer(b,dtype='<u4',count=2*edges,offset=ix).reshape(edges,2).astype(np.int64);ix+=edges*8
pin=torch.tensor(np.frombuffer(b,dtype='<u4',count=n,offset=ix).astype(bool));ix+=n*4
a=torch.tensor(np.frombuffer(b,dtype='<f4',offset=ix).reshape(samples,n,9).copy())
graph=MeshGraph.build(torch.tensor(np.concatenate([e,e[:,::-1]]).T.copy()),n)
net=LearnedOptimizer(width=16,depth=1,initial_scale=1e-4)
opt=torch.optim.AdamW(net.parameters(),lr=.003)
def calc(k):
 grad=a[k:k+1,:,:3]
 hist=History(a[k:k+1,:,3:6],a[k:k+1,:,6:9],torch.full((1,1,3),math.log(1e-4)))
 feat,raw=node_features(gradient=grad,history=hist,pinned=pin)
 h,dr=net.encode(feat.flatten(0,1),graph);dr=dr.reshape(1,n,3)
 rms=(raw.square().sum()/((~pin).sum()*3)).sqrt().clamp_min(1e-8)
 target=torch.tanh(-raw/rms)
 loss=(dr[:,~pin,:]-target[:,~pin,:]).square().mean()
 return loss
for ep in range(12):
 for k in torch.randperm(144).tolist():
  opt.zero_grad();loss=calc(k);loss.backward();opt.step()
 with torch.no_grad(): val=sum(calc(k).item() for k in range(144,180))/36
 if ep in (0,3,7,11): print('epoch',ep,'heldout_loss',val,flush=True)
net.eval()
with torch.no_grad():
 d=[]
 for k in range(144,180):
  grad=a[k:k+1,:,:3];hist=History(a[k:k+1,:,3:6],a[k:k+1,:,6:9],torch.full((1,1,3),math.log(1e-4)))
  up,_=net(gradient=grad,history=hist,pinned=pin,graph=graph);d.append((grad*up.masked_fill(pin[None,:,None],0)).sum().item())
 print('holdout descent',sum(x<0 for x in d),len(d),'mean directional derivative',np.mean(d),flush=True)
 assert all(x<0 for x in d)
 # Exact released architecture evaluation record; native C++ parity check.
 k=179;grad=a[k:k+1,:,:3];hist=History(a[k:k+1,:,3:6],a[k:k+1,:,6:9],torch.full((1,1,3),math.log(1e-4)))
 up,_=net(gradient=grad,history=hist,pinned=pin,graph=graph)
 (r/'reference.txt').write_text('\n'.join(' '.join(map(str,row.tolist())) for row in up[0])+'\n')
 weights=net.state_dict()
 with (r/'generated-weights.hpp').open('w') as f:
  f.write('#pragma once\nnamespace rugid_fabric_nedo_weights {\n')
  for name,t in weights.items():
   vals=t.detach().cpu().numpy().flatten()
   s=name.replace('.','_')
   f.write(f'inline constexpr float {s}[{len(vals)}]={{'+','.join(format(float(x),'.9g')+('f' if '.' in format(float(x),'.9g') or 'e' in format(float(x),'.9g') else '.0f') for x in vals)+'};\n')
  f.write('}\n')
 print('parameters',sum(t.numel() for t in weights.values()),'torch',torch.__version__,flush=True)
 torch.save({'state_dict':weights,'width':16,'depth':1,'origin':'RUGID synthetic only; supervised native-gradient objective'},r/'rugid-synthetic-weights.pt')
