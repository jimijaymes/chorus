import re
s=open('core.h').read()
s=s[:s.index('struct Old')]+s[s.index('struct New'):]
def save(n,t):open(n+'.h','w').write('namespace '+n+' {\n'+t+'\n}\n')
save('base',s)
s=s.replace('float hz,double sr)','float a)').replace('    const float a=std::exp(-2.0f*(float)pi*hz/(float)sr);','')
pre='    auto coeff=[&](float hz){return std::exp(-2.0f*(float)pi*hz/(float)fs);};\n'
for key,exp in re.findall(r'const float (preHz|adcHz|preCut|postCut|fbCutoff)=([^;]*);',s):
 s=s.replace('const float '+key+'='+exp+';','').replace(','+key+',fs)',','+exp+',fs)')
s=s.replace('const float cutoff=model==3?bandwidth[model]*(.91f+.09f*v):bandwidth[model];','')
s=s.replace('const bool midiverb=model==4;','')
pre+='    const bool midiverb=model==4; float cf[6];for(int v=0;v<6;v++)cf[v]=coeff(model==3?bandwidth[model]*(.91f+.09f*v):bandwidth[model%8]);\n'
for k,line in enumerate(s.splitlines()):
 if ('onePole(' in line or 'highpass(' in line) and ',fs)' in line:
  pos=line.index(',s.');pos=line.index(',',pos+1)
  if 'highpass(' in line:pos=line.index(',',pos+1)
  exp=line[pos+1:line.index(',fs)')]
  var='f'+str(k)
  if exp=='cutoff':var='cf[v]'
  else:pre+='    const float '+var+'=coeff('+exp.replace('bandwidth[model]','bandwidth[model%8]')+');\n'
  s=s.replace(line,line[:pos+1]+var+line[line.index(',fs)')+3:])
s=s.replace('    for(int sample=begin;',pre+'    for(int sample=begin;')
save('cache',s)
s=s.replace('s.bbdWrite=(s.bbdWrite+1)%packets;', 'if(++s.bbdWrite==packets)s.bbdWrite=0;').replace('index%=n; if(index<0) index+=n;', 'if(index<0)index+=n;else if(index>=n)index-=n;').replace('write=(write+1)%(int)delay.size();','if(++write==(int)delay.size())write=0;')
save('wrap',s)
s=s.replace('            float wet=0.0f;', '            float shared=0;float wet=0.0f;').replace('else if(model>=4&&model<=6)\n                {\n                    // Model-specific','else if(model>=5&&model<=6&&v>0)input=shared;\n                else if(model>=4&&model<=6)\n                {\n                    // Model-specific').replace('else input=std::round(input*steps+d1-d2)/steps;', 'else shared=input=std::round(input*steps+d1-d2)/steps;')
s=s.replace('delayed=s.read(delaySamples);\n                    s.push(input);','auto& line=voices[ch][0];delayed=line.read(delaySamples);if(v==voicesUsed-1)line.push(input);')
save('share',s)
s=s.replace('const float p=(float)write-', 'const double p=(double)write-')
save('precise',s)
