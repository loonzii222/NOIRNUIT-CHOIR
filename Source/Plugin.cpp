#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <signalsmith-stretch.h>
#include <array>
#include <cmath>
#include <vector>
using namespace juce;
namespace {
constexpr int N=6, chunk=128;
constexpr float pi=MathConstants<float>::pi;
const char* names[N]={"DOUBLE L","DOUBLE R","LOW","HARMONY L","HARMONY R","HIGH"};
const char* fields[]={"level","pitch","pan","formant","delay","tone"};
const char* labels[]={"LEVEL dB","PITCH st","PAN %","FORMANT st","DELAY ms","TONE %"};
constexpr float defaults[N][6]={{-9,-.08f,-70,-.35f,14,-10},{-9,.09f,70,.25f,25,-5},{-18,-12,-25,-1.2f,32,-35},{-13,3,-85,-.2f,38,-15},{-14,7,85,.3f,45,5},{-21,12,35,.8f,52,15}};
constexpr float lows[]={-60,-12,-100,-4,0,-100}, highs[]={6,12,100,4,90,100}, steps[]={.1f,.01f,1,.05f,1,1};
const char* globals[]={"mix2","human2","space2","focus2","output2"};
const char* globalNames[]={"CHOIR %","HUMAN %","SPACE %","FOCUS %","OUTPUT dB"};
constexpr float globalLo[]={0,0,0,0,-24},globalHi[]={100,100,100,100,6},globalDef[]={55,30,22,55,0};
String id(int v,int f){return "v"+String(v)+"_"+fields[f];}
AudioProcessorValueTreeState::ParameterLayout layout(){AudioProcessorValueTreeState::ParameterLayout p;for(int v=0;v<N;++v)for(int f=0;f<6;++f)p.add(std::make_unique<AudioParameterFloat>(ParameterID{id(v,f),1},String(names[v])+" "+labels[f],NormalisableRange<float>(lows[f],highs[f],steps[f]),defaults[v][f]));for(int i=0;i<5;++i)p.add(std::make_unique<AudioParameterFloat>(ParameterID{globals[i],1},globalNames[i],NormalisableRange<float>(globalLo[i],globalHi[i],.1f),globalDef[i]));return p;}
struct Delay {std::vector<float> data;int pos=0;void init(int n){data.assign((size_t)n,0);pos=0;} float tick(float x,float delay){data[(size_t)pos]=x;float r=(float)pos-jlimit(0.f,(float)data.size()-2,delay);if(r<0)r+=(float)data.size();int a=(int)r,b=(a+1)%(int)data.size();float y=data[(size_t)a]+(r-a)*(data[(size_t)b]-data[(size_t)a]);pos=(pos+1)%(int)data.size();return y;}};
struct Voice {signalsmith::stretch::SignalsmithStretch<float> shifter;Delay delay;float phase=0,lo=0,hi=0,env=0,gain=0,pan=0,delayMs=0;std::array<float,chunk> output{};};
}
class Choir final:public AudioProcessor {
public:
 AudioProcessorValueTreeState state{*this,nullptr,"CHOIR2",layout()};
 Choir():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)){for(int v=0;v<N;++v)for(int f=0;f<6;++f)p[v][f]=state.getRawParameterValue(id(v,f));for(int i=0;i<5;++i)g[i]=state.getRawParameterValue(globals[i]);}
 const String getName()const override{return "NOIRNUIT CHOIR";} bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}double getTailLengthSeconds()const override{return 6;}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
 bool isBusesLayoutSupported(const BusesLayout& l)const override{auto a=l.getMainInputChannelSet(),b=l.getMainOutputChannelSet();return (a==AudioChannelSet::mono()||a==AudioChannelSet::stereo())&&b==AudioChannelSet::stereo();}
 void prepareToPlay(double sr,int)override{rate=(float)sr;for(int i=0;i<N;++i){auto& v=voices[i];v.shifter.presetDefault(1,rate);v.shifter.reset();v.shifter.setFormantBase(0);v.delay.init((int)(rate*.15f)+8);v.phase=i*1.17f;v.lo=v.hi=v.env=0;v.gain=Decibels::decibelsToGain(p[i][0]->load());v.pan=p[i][2]->load()*.01f;v.delayMs=p[i][4]->load();}latency=voices[0].shifter.inputLatency()+voices[0].shifter.outputLatency();setLatencySamples(latency);for(auto& d:dry)d.init(latency+8);reverb.setSampleRate(sr);reverb.reset();fast=slow=0;for(int i=0;i<5;++i){smooth[i].reset(sr,.035);smooth[i].setCurrentAndTargetValue(g[i]->load());}ready=true;}
 void releaseResources()override{ready=false;}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{ScopedNoDenormals no;if(!ready)return;const int n=b.getNumSamples();auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);const bool stereo=getTotalNumInputChannels()>1;for(int i=0;i<5;++i)smooth[i].setTargetValue(g[i]->load());Reverb::Parameters rp;rp.roomSize=.78f;rp.damping=.6f;rp.width=1;rp.dryLevel=0;rp.wetLevel=1;reverb.setParameters(rp);
 const float hp=1-std::exp(-2*pi*125/rate),fastK=1-std::exp(-1/(.005f*rate)),slowK=1-std::exp(-1/(.09f*rate)),smoothing=1-std::exp(-1/(.035f*rate));
 for(int off=0;off<n;off+=chunk){int len=jmin(chunk,n-off);for(int s=0;s<len;++s)input[s]=.5f*(l[off+s]+(stereo?r[off+s]:l[off+s]));float human=g[1]->load()*.01f;std::array<float,N> lp{},targetGain{},targetPan{},targetDelay{};
 for(int i=0;i<N;++i){auto& v=voices[i];v.phase=std::fmod(v.phase+2*pi*(.15f+.07f*i)*len/rate,2*pi);float drift=std::sin(v.phase)*human*.12f;v.shifter.setTransposeSemitones(p[i][1]->load()+drift,8000.f/rate);v.shifter.setFormantSemitones(p[i][3]->load(),true);const float* in[]={input.data()};float* out[]={v.output.data()};v.shifter.process(in,len,out,len);lp[i]=1-std::exp(-2*pi*jlimit(1300.f,14000.f,6200.f+p[i][5]->load()*48.f)/rate);targetGain[i]=p[i][0]->load()<=-59.9f?0:Decibels::decibelsToGain(p[i][0]->load());targetPan[i]=p[i][2]->load()*.01f;targetDelay[i]=jlimit(0.f,95.f,p[i][4]->load()+std::sin(v.phase+1.3f)*human*3.f);}
 for(int s=0;s<len;++s){float dl=dry[0].tick(l[off+s],(float)latency),dr=dry[1].tick(stereo?r[off+s]:l[off+s],(float)latency);float a=std::abs(.5f*(dl+dr));fast+=fastK*(a-fast);slow+=slowK*(a-slow);float wetL=0,wetR=0;
 for(int i=0;i<N;++i){auto& v=voices[i];v.gain+=smoothing*(targetGain[i]-v.gain);v.pan+=smoothing*(targetPan[i]-v.pan);v.delayMs+=smoothing*(targetDelay[i]-v.delayMs);float y=v.delay.tick(v.output[s],v.delayMs*.001f*rate);v.lo+=hp*(y-v.lo);y-=v.lo;v.hi+=lp[i]*(y-v.hi);y=v.hi;float absY=std::abs(y);v.env+=(absY-v.env)*(absY>v.env?fastK:slowK);float comp=std::pow(jmax(1.f,v.env/.075f),-.45f);y*=comp*v.gain;wetL+=y*std::sqrt(.5f*(1-v.pan));wetR+=y*std::sqrt(.5f*(1+v.pan));}
 float mix=smooth[0].getNextValue()*.01f;smooth[1].getNextValue();float space=smooth[2].getNextValue()*.01f,focus=smooth[3].getNextValue()*.01f,out=Decibels::decibelsToGain(smooth[4].getNextValue());float duck=1-focus*.65f*jlimit(0.f,1.f,(fast-slow)/(slow+.006f));wetL*=duck;wetR*=duck;float revL=wetL,revR=wetR;reverb.processStereo(&revL,&revR,1);wetL+=space*.5f*revL;wetR+=space*.5f*revR; // parallel balance, full wet at 100%
 float dryGain=mix<.75f?1.f:(1-mix)*4.f; l[off+s]=out*(dl*dryGain+wetL*mix);r[off+s]=out*(dr*dryGain+wetR*mix);
 }} }
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
 void getStateInformation(MemoryBlock& dest)override{if(auto xml=state.copyState().createXml())copyXmlToBinary(*xml,dest);}void setStateInformation(const void* data,int bytes)override{if(auto xml=getXmlFromBinary(data,bytes))if(xml->hasTagName(state.state.getType()))state.replaceState(ValueTree::fromXml(*xml));}
private:std::array<Voice,N> voices;std::array<Delay,2> dry;std::array<float,chunk> input{};std::atomic<float>* p[N][6]{};std::atomic<float>* g[5]{};std::array<SmoothedValue<float>,5> smooth;Reverb reverb;float rate=44100,fast=0,slow=0;int latency=0;bool ready=false;
};
class Editor final:public AudioProcessorEditor {
 using Attachment=AudioProcessorValueTreeState::SliderAttachment;
public:explicit Editor(Choir& c):AudioProcessorEditor(c),proc(c){skin.setColour(Slider::rotarySliderFillColourId,Colour(0xffd0b58a));skin.setColour(Slider::rotarySliderOutlineColourId,Colour(0xff45474a));skin.setColour(Slider::thumbColourId,Colour(0xffe6d9c2));skin.setColour(Slider::textBoxTextColourId,Colour(0xffe6dfd0));skin.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);setLookAndFeel(&skin);for(int v=0;v<N;++v)for(int f=0;f<6;++f)setup(v*6+f,id(v,f));for(int i=0;i<5;++i)setup(36+i,globals[i]);for(int i=0;i<3;++i){buttons[i].setButtonText(StringArray{"DOUBLES","MINOR STACK","MAJOR STACK"}[i]);addAndMakeVisible(buttons[i]);buttons[i].onClick=[this,i]{preset(i);};}setSize(860,650);}
 ~Editor()override{setLookAndFeel(nullptr);}
 void setup(int index,const String& key){auto& s=sliders[index];s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(Slider::TextBoxBelow,false,78,19);addAndMakeVisible(s);attach[index]=std::make_unique<Attachment>(proc.state,key,s);}
 void preset(int mode){for(int v=0;v<N;++v)for(int f=0;f<6;++f){float value=defaults[v][f];if(mode==0&&v>=2&&f==0)value=-60;if(mode==2&&v==3&&f==1)value=4;auto* p=proc.state.getParameter(id(v,f));p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();}}
 void paint(Graphics& g)override{g.fillAll(Colour(0xff121416));g.setColour(Colour(0xffa4a5a2));g.setFont(12.f);g.drawText("N O I R N U I T   /   A U D I O",24,12,300,20,Justification::centredLeft);g.setColour(Colour(0xffeee6d4));g.setFont(34.f);g.drawText("CHOIR",24,30,300,45,Justification::centredLeft);g.setFont(13.f);g.drawText("VOCAL ENSEMBLE / 02",590,18,246,25,Justification::centredRight);for(int v=0;v<N;++v){int y=115+v*70;g.setColour(Colour(v%2?0xff1a1d20:0xff202326));g.fillRoundedRectangle(16.f,(float)y,828.f,67.f,7.f);g.setColour(Colour(0xffd6c6ab));g.setFont(13.f);g.drawText(names[v],28,y,124,67,Justification::centredLeft);}g.setColour(Colour(0xff9fa19e));g.setFont(11.f);for(int f=0;f<6;++f)g.drawText(labels[f],150+f*113,94,105,19,Justification::centred);for(int i=0;i<5;++i)g.drawText(globalNames[i],24+i*165,541,155,19,Justification::centred);}
 void resized()override{for(int v=0;v<N;++v)for(int f=0;f<6;++f)sliders[v*6+f].setBounds(150+f*113,115+v*70,105,67);for(int i=0;i<5;++i)sliders[36+i].setBounds(24+i*165,562,155,82);for(int i=0;i<3;++i)buttons[i].setBounds(374+i*154,57,146,28);}
private:Choir& proc;LookAndFeel_V4 skin;std::array<Slider,41> sliders;std::array<std::unique_ptr<Attachment>,41> attach;std::array<TextButton,3> buttons;
};
AudioProcessorEditor* Choir::createEditor(){return new Editor(*this);}AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Choir();}
