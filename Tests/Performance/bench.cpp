#include "mock.h"
#include "base.h"
#include "cache.h"
#include "wrap.h"
#include "share.h"
#include "precise.h"
#include <ctime>
using Buf=juce::AudioBuffer<float>;
double now(){timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1e9+t.tv_nsec;}
int main(){
 juce::MidiBuffer midi;
 for(int m=0;m<14;m++){
 base::New a;cache::New b;wrap::New c;share::New d;precise::New e;
 auto init=[&](auto& p){auto& v=p.parameters.v;v["model"]=m>=12?1:m%11;v["studio"]=m==11;v["rate"]=1.3;v["mix"]=.6;v["depth"]=.7;v["width"]=.85;v["mode"]=m==10;v["dmmEngine"]=m==12;v["dmmDelay"]=22;v["dmmShortDelay"]=m==13?5:10;v["dmmSeparation"]=m==13?4:0;v["flangeManual"]=.5;v["studioRate"]=.25;v["studioDepth"]=.35;v["monoStereo"]=1;p.prepareToPlay(48000,128);};
 init(a);init(b);init(c);init(d);init(e);
 std::vector<double> cost[5];double diff[5]{},ref=0;Buf x(2,128);
 for(int j=0;j<480;j++){
 if(fread(x.z[0].data(),4,128,stdin)!=128)return 2;x.z[1]=x.z[0];Buf y[]={x,x,x,x,x};
 for(int k=0;k<5;k++){int i=(k+j)%5;double start=now();
 switch(i){case 0:a.processBlock(y[i],midi);break;case 1:b.processBlock(y[i],midi);break;case 2:c.processBlock(y[i],midi);break;case 3:d.processBlock(y[i],midi);break;case 4:e.processBlock(y[i],midi);}
 double elapsed=now()-start;if(j>30)cost[i].push_back(elapsed/128);}
 for(int ch=0;ch<2;ch++)for(int h=0;h<128;h++){double z=y[0].z[ch][h];ref+=z*z;for(int i=1;i<5;i++){double w=z-y[i].z[ch][h];diff[i]+=w*w;}}
 }
 rewind(stdin);printf("%d",m);for(int i=0;i<5;i++){auto& t=cost[i];sort(t.begin(),t.end());printf(" %.2f %.2f",t[t.size()/2],10*log10(1e-30+diff[i]/ref));}puts("");fflush(stdout);}
}
