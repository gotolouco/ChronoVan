# usage: python3 shotdiff.py dirA dirB [from] [to]  -- per shot: share of pixels differing by more than 16 (of 255) in any channel, and the mean absolute difference
import sys,os,glob
from PIL import Image, ImageChops
import numpy as np
A,B=sys.argv[1],sys.argv[2]
lo=int(sys.argv[3]) if len(sys.argv)>3 else 0
hi=int(sys.argv[4]) if len(sys.argv)>4 else 10**9
for f in sorted(os.path.basename(x) for x in glob.glob(os.path.join(A,'shot_*.ppm'))):
    n=int(f[5:10])
    if n<lo or n>hi or not os.path.exists(os.path.join(B,f)): continue
    a=np.asarray(Image.open(os.path.join(A,f)).convert('RGB'),dtype=np.int16); b=np.asarray(Image.open(os.path.join(B,f)).convert('RGB'),dtype=np.int16)
    d=np.abs(a-b); big=(d.max(axis=2)>16).mean()*100
    print(f'{n:5d} pct_over16={big:6.2f} mean={d.mean():6.3f}')
