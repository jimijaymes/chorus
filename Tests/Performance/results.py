import numpy as np
a=np.stack([np.loadtxt(p)[:,1:].reshape(14,5,2) for p in ['costs','costs2','costs3']])
v=np.median(a[:,:,:,0],axis=0)
print('max null',a[:,:,:,1].max(axis=(0,1)))
print(np.c_[np.arange(14),100*(1-v[:,1:]/v[:,0:1])].round(1))
print(np.median(100*(1-v[:12,1:]/v[:12,0:1]),axis=0))
