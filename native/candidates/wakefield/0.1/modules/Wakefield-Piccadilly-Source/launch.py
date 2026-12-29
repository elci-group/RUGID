import subprocess,zipfile,sys,os
z=zipfile.ZipFile('/tmp/hh-stage11/mini-stage05.zip');fds=[]
for n,k in [('mini.triz','MINI_TRI'),('mini-atlas.rgbz','MINI_ATLAS')]:
 fd=os.memfd_create(n);os.write(fd,z.read(n));os.lseek(fd,0,0);fds.append(fd);os.environ[k]=f'/proc/self/fd/{fd}'
os.environ.update(TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=os.path.abspath('native-bank.bin'),TEEF_HUMAN_BANK='/tmp/teef-playthrough/run/assets')
subprocess.run(["./runner",sys.argv[1]],pass_fds=fds,check=True)
