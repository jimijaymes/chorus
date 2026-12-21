#include "mock.h"
#include "core.h"
using Buffer=juce::AudioBuffer<float>;
juce::MidiBuffer midi;
template<class P> void setup(P& p,int m,std::string prefix="",float rate=1.4f){
 auto& a=p.parameters.v;
 a[prefix+"model"]=m==11?0:m;a[prefix+"studio"]=m==11;
 a[prefix+"rate"]=rate;a[prefix+"mix"]=.65;a[prefix+"depth"]=.55;a[prefix+"width"]=.8;
 a[prefix+"dmmDelay"]=22;a[prefix+"dmmShortDelay"]=10;a[prefix+"flangeManual"]=.5;
 a[prefix+"studioRate"]=.25;a[prefix+"studioDepth"]=.35;
 a[prefix+"monoStereo"]=1;
}
template<class P> Buffer run(P& p,Buffer x){p.processBlock(x,midi);for(auto &v:x.z)for(float a:v)assert(std::isfinite(a));return x;}
Buffer signal(int ch,int n){Buffer x(ch,n);for(int c=0;c<ch;c++)for(int i=0;i<n;i++)x.z[c][i]=.15*sin(.026*i*(c+1))+.07*cos(.257*i);return x;}
int main(){
 int count=0;
 for(int hz:{44100,48000,96000})for(int ch:{1,2})for(int m=0;m<=11;m++){
  Old old; New p;setup(old,m);setup(p,m);setup(p,7,"b_");old.prepareToPlay(hz,32);p.prepareToPlay(hz,32);
  auto x=signal(ch,8193);assert(run(old,x).z==run(p,x).z);count++;
 }
 printf("Single exact %d\n",count);count=0;
 auto x=signal(2,4099);
 for(int m=0;m<=11;m++)for(int n=0;n<=11;n++){
  New p,q,r;setup(p,m);setup(p,n,"b_",3.2);setup(q,m);setup(r,n,"",3.2);
  p.parameters.v["chain"]=1;
  for(auto *ptr:{&p,&q,&r})ptr->prepareToPlay(48000,64);
  assert(p.latency==288*((m==11)+(n==11)));
  r.a.randomSeed=p.b.randomSeed;
  assert(run(p,x).z==run(r,run(q,x)).z);count++;
 }
 printf("Independent pairs exact %d\n",count);count=0;
 for(int m=0;m<=10;m++)for(int n=0;n<=10;n++){
  New p,q;
  for(auto *ptr:{&p,&q}){
   setup(*ptr,m);setup(*ptr,n,"b_",ptr==&p?.06:5.9);
   auto& a=ptr->parameters.v;a["chain"]=1;a["link"]=1;a["phaseOffset"]=90;
   ptr->prepareToPlay(48000,32);
  }
  auto y=run(p,x);assert(y.z==run(q,x).z);
  auto& v=p.b.voices[0][0];
  assert(std::abs(std::remainder(v.phase-p.a.voices[0][0].phase-.25,1.))<1e-10);
  auto before=v.phase;
  p.parameters.v["link"]=0;run(p,signal(2,1));
  assert(p.parameters.v["b_rate"]==.06f);
  New native;setup(native,n,"",.06);native.prepareToPlay(48000,1);run(native,signal(2,1));
  assert(std::abs(std::remainder(v.phase-before-native.a.voices[0][0].phase,1.))<1e-10);
  count++;
 }
 printf("Sync offset and restore %d\n",count);
 New p,q;for(auto* ptr:{&p,&q}){
  setup(*ptr,0);setup(*ptr,3,"b_");ptr->parameters.v["chain"]=1;ptr->parameters.v["link"]=1;
  ptr->prepareToPlay(48000,64);
 }
 auto left=x;std::fill(left.z[1].begin(),left.z[1].end(),0);
 assert(run(p,left).z[1]==run(q,Buffer(2,4099)).z[1]);
 printf("Stereo isolation passed\n");
 for(int link:{0,1})for(int m=0;m<11;++m){
  New normal,swapped;
  for(auto* ptr:{&normal,&swapped}){
   setup(*ptr,m);setup(*ptr,m,"b_");
   ptr->parameters.v["chain"]=1;ptr->parameters.v["link"]=link;
   ptr->parameters.v["mode"]=m==9?0:1;ptr->parameters.v["b_mode"]=m==9?0:1;
   ptr->prepareToPlay(48000,32);
  }
  swapped.parameters.v["swapLfo"]=1;
  auto y0=run(normal,x), y1=run(swapped,x);
  if(y0.z==y1.z)fprintf(stderr,"no movement %d %d\n",m,link);assert(y0.z!=y1.z);
  assert(swapped.a.polarity==1 && swapped.b.polarity==-1);
  for(int i=0;i<2;i++)for(int j=0;j<6;j++){
   auto& va=swapped.a.voices[i][j];auto& vb=swapped.b.voices[i][j];
   assert(va.phase==vb.phase);
   assert(va.phase==normal.a.voices[i][j].phase);
  }
  swapped.parameters.v["swapLfo"]=0;
  run(swapped,signal(2,512));assert(swapped.b.polarity==1);
 }
 printf("LFO Swap passed on all 11 models with sync off and on\n");
 for(int deg:{0,90,180,270,360}){
  New full,chunked;
  for(auto *ptr:{&full,&chunked}){
   setup(*ptr,3);setup(*ptr,6,"b_");
   ptr->parameters.v["chain"]=1;ptr->parameters.v["link"]=1;
   ptr->parameters.v["phaseOffset"]=deg;ptr->prepareToPlay(48000,64);
  }
  auto whole=run(full,x);
  for(int i=0;i<x.getNumSamples();i+=97){
   int n=std::min(97,x.getNumSamples()-i);Buffer part(2,n);
   for(int c=0;c<2;++c)std::copy_n(x.z[c].begin()+i,n,part.z[c].begin());
   part=run(chunked,part);
   for(int c=0;c<2;++c)assert(std::equal(part.z[c].begin(),part.z[c].end(),whole.z[c].begin()+i));
  }
  assert(std::abs(std::remainder(full.b.voices[0][0].phase-full.a.voices[0][0].phase-deg/360.,1.))<1e-10);
 }
 printf("Five phase offsets and variable block sizes passed\n");
 // Measure the base time directly from BBD clock ticks before the ring wraps.
 int cases=0;
 for(int hz:{44100,48000,96000})for(int engine:{0,1})
 for(float centre:engine?std::array<float,3>{19.5f,22.f,40.f}:std::array<float,3>{5.f,10.f,35.f})
 for(float spread:{0.f,1.25f,4.f})for(int channels:{1,2}){
  New p;setup(p,1);setup(p,1,"b_");
  auto& v=p.parameters.v;
  v["chain"]=1;v["link"]=1;v["swapLfo"]=1;
  for(std::string prefix:{"","b_"}){
   v[prefix+"dmmEngine"]=engine;v[prefix+"depth"]=0;
   v[prefix+(engine?"dmmDelay":"dmmShortDelay")]=centre;
  }
  v["dmmSeparation"]=spread;v["b_dmmSeparation"]=4.f-spread;
  p.prepareToPlay(hz,16);run(p,signal(channels,16));
  for(auto* slot:{&p.a,&p.b})for(int ch=0;ch<channels;++ch){
   auto& voice=slot->voices[ch][0];
   const double ms=(engine?4096.:1024.)*16000./(hz*(voice.bbdWrite+voice.clockPhase));
   const float shift=slot==&p.a?spread:4.f-spread;
   assert(std::abs(ms-(centre+(channels==1?0:ch?shift:-shift)))<.00001);
  }
  ++cases;
 }
 printf("DMM base timing passed %d cases in both slots\n",cases);
 for(int m=0;m<12;++m){
  New dry,wide;
  for(auto* ptr:{&dry,&wide}){
   setup(*ptr,m);ptr->parameters.v["dmmSeparation"]=ptr==&wide?4:0;
   ptr->prepareToPlay(48000,128);
  }
  auto source=signal(m==1?1:2,4099);
  assert(run(dry,source).z==run(wide,source).z);
 }
 for(int engine:{0,1}){
  New p;setup(p,1);auto& v=p.parameters.v;
  v["dmmEngine"]=engine;v["dmmDelay"]=22;v["dmmShortDelay"]=22;
  v["depth"]=0;v["mix"]=1;v["dmmSeparation"]=4;p.prepareToPlay(48000,32);
  Buffer impulse(2,4096);impulse.z[0][0]=impulse.z[1][0]=.2f;
  auto out=run(p,impulse);
  auto peak=[](const auto& c){return std::max_element(c.begin(),c.end(),[](float u,float w){return std::abs(u)<std::abs(w);})-c.begin();};
  const auto gap=peak(out.z[1])-peak(out.z[0]);
  printf("DMM engine %d impulse gap %ld samples at 48 kHz\n",engine,(long)gap);
  assert(std::abs(gap-384)<=2);
 }
 // Confirm the editor sees independent A and B clock targets, including wrap.
 New scope;
 setup(scope,1);setup(scope,1,"b_");
 auto& sv=scope.parameters.v;
 sv["chain"]=1;sv["link"]=1;sv["depth"]=0;sv["b_depth"]=0;
 sv["dmmEngine"]=1;sv["dmmSeparation"]=4;sv["b_dmmSeparation"]=1;
 scope.prepareToPlay(48000,128);
 std::array<uint32_t,256> samples{};
 assert(scope.readSweep(false,samples)==0);
 for(int i=0;i<500;++i)run(scope,signal(2,128));
 for(bool slot:{false,true}){
  assert(scope.readSweep(slot,samples)==256);
  for(auto pair:samples){
   assert((pair&65535u)==(slot?9000u:18000u));
   assert((pair>>16)==(slot?11000u:26000u));
  }
 }
 puts("Independent scope timing and wrap passed");
}
