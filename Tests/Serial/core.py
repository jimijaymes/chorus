from pathlib import Path
import re
def make(folder,name):
 h=Path(folder+'/PluginProcessor.h').read_text()
 c=Path(folder+'/PluginProcessor.cpp').read_text()
 def extract(start,end):return c[c.index(start):c.index(end,c.index(start))]
 pre=h[h.index('private:\n    struct'):h.index('    JUCE_DECLARE')]
 methods=extract('void ChorusProcessor::','juce::AudioProcessorValueTreeState::ParameterLayout')
 methods+=extract('void ChorusProcessor::prepareToPlay','juce::AudioProcessorEditor* ChorusProcessor::')
 methods=methods.replace('ChorusProcessor',name)
 if name=='New':
  methods+=extract('void ChorusProcessor::Stage::bind','void ChorusProcessor::timerCallback').replace('ChorusProcessor',name)
  init='a.bind(parameters,"");b.bind(parameters,"b_");dual=&parameters.v["chain"];linked=&parameters.v["link"];offsetDegrees=&parameters.v["phaseOffset"];swapLfo=&parameters.v["swapLfo"];'
  pre+='int currentLatency() const;' if 'int currentLatency' not in pre else ''
 else:
  init=''
  methods=c[c.index('float onePole'):c.index('\n}\nvoid ChorusProcessor::')]+methods
  methods=methods.replace('onePole(', 'legacyPole(').replace('highpass(', 'legacyHighpass(')
 pre=pre.replace('private:','public:').replace('void timerCallback() override;','')
 return 'struct '+name+''' {
 juce::AudioProcessorValueTreeState parameters;
 int latency=0;
 void setLatencySamples(int x){latency=x;}
 void prepareToPlay(double,int);
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&);
 '''+name+'(){'+init+'}'+pre+'};\n'+methods
p=Path('Source/PluginProcessor.cpp').read_text()
Path('core.h').write_text(p[p.index('namespace {'):p.index('void ChorusProcessor::')]+make('old','Old')+make('Source','New'))
