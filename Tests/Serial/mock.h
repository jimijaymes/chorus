#include <algorithm>
#include <atomic>
#include <vector>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <cassert>
namespace juce{
using String=std::string;
template<class T>T jlimit(T a,T b,T c){return std::clamp(c,a,b);}
template<class T>T jmin(T a,T b){return std::min(a,b);}
template<class T>T jmax(T a,T b){return std::max(a,b);}
template<class T>T jmap(T x,T a,T b,T c,T d){return c+(x-a)*(d-c)/(b-a);}
struct AudioProcessorValueTreeState{std::map<String,std::atomic<float>> v;auto*getRawParameterValue(String k){return &v[k];}};
struct Decibels{static float decibelsToGain(float x){return std::pow(10.f,x/20.f);}};
struct MidiBuffer{};struct ScopedNoDenormals{};
template<class T>struct AudioBuffer{
 std::vector<std::vector<T>> z;
 AudioBuffer(int ch,int n):z(ch,std::vector<T>(n)){}
 int getNumSamples(){return z[0].size();}int getNumChannels(){return z.size();}
 T getSample(int c,int i){return z.at(c).at(i);}void setSample(int c,int i,T t){z.at(c).at(i)=t;}
 void clear(int,int,int){}
};
}
