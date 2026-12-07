#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>
using namespace juce;
namespace {
constexpr float pi = MathConstants<float>::pi;
struct Spec { const char* id; const char* name; float lo, hi, def, step; };
constexpr Spec specs[] = {{"voices","Voices",2,32,12,1},{"human","Humanize",0,100,45,1},{"width","Width",0,100,85,1},{"detune","Detune",0,35,12,.1f},{"timing","Timing",0,65,24,.1f},{"tone","Tone",-100,100,-15,1},{"follow","Follow",0,100,65,1},{"space","Space",0,100,22,1},{"mix","Mix",0,100,40,1},{"level","Level",-24,6,0,.1f}};
AudioProcessorValueTreeState::ParameterLayout layout(){ AudioProcessorValueTreeState::ParameterLayout p; for(auto s:specs) p.add(std::make_unique<AudioParameterFloat>(ParameterID{s.id,1},s.name,NormalisableRange<float>(s.lo,s.hi,s.step),s.def)); p.add(std::make_unique<AudioParameterChoice>(ParameterID{"harmony",1},"Harmony",StringArray{"Unison","Octaves","Fifths","Open choir"},0)); return p; }
struct Voice { float phase=0, lfo=0, speed=0, cents=0, delay=0, pan=0, colour=0, gain=0, low=0, presence=0, active=0; };
}
class Choir final : public AudioProcessor {
public:
 AudioProcessorValueTreeState state{*this,nullptr,"CHOIR",layout()};
 Choir():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)) { for(size_t i=0;i<10;++i) params[i]=state.getRawParameterValue(specs[i].id); harmony=state.getRawParameterValue("harmony"); }
 const String getName() const override {return "NOIRNUIT CHOIR";}
 bool acceptsMidi() const override{return false;} bool producesMidi() const override{return false;} bool isMidiEffect() const override{return false;}
 double getTailLengthSeconds() const override{return 5.;}
 int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{} const String getProgramName(int) override{return {}; } void changeProgramName(int,const String&) override{}
 bool isBusesLayoutSupported(const BusesLayout& l) const override {auto in=l.getMainInputChannelSet(),out=l.getMainOutputChannelSet(); return (in==AudioChannelSet::mono()||in==AudioChannelSet::stereo())&&(out==AudioChannelSet::stereo()||out==in);}
 void prepareToPlay(double sr,int) override {
  rate=static_cast<float>(sr); ring.assign(static_cast<size_t>(sr*.35)+8,0); write=0; env=fast=slow=0; wetHP={}; wetPrev={};
  Random rng(0x4e4f4952); for(int i=0;i<32;++i){auto& v=voices[(size_t)i];v={};v.phase=rng.nextFloat();v.lfo=rng.nextFloat()*2*pi;v.speed=.12f+rng.nextFloat()*.65f;v.cents=(i%2?1.f:-1.f)*(.25f+.75f*rng.nextFloat());v.delay=.15f+.85f*rng.nextFloat();v.pan=(i%2?1.f:-1.f)*(.25f+.75f*rng.nextFloat());v.colour=rng.nextFloat()*2-1;v.gain=.8f+.2f*rng.nextFloat();}
  for(size_t i=0;i<10;++i){smooth[i].reset(sr,.035);smooth[i].setCurrentAndTargetValue(params[i]->load());} reverb.reset();reverb.setSampleRate(sr); mode=roundToInt(harmony->load()); previousMode=mode; modeFade=1;
 }
 void releaseResources() override {ring.clear();}
 float read(float d) const {float pos=(float)write-d; if(pos<0)pos+=(float)ring.size(); auto raw=(size_t)pos;auto a=raw%ring.size();auto b=(a+1)%ring.size();float f=pos-(float)raw;return ring[a]+f*(ring[b]-ring[a]);}
 static float interval(int m,int i){ if(m==1)return i%4==0?-12.f:i%4==1?12.f:0.f; if(m==2)return i%4==0?7.f:i%4==1?-5.f:0.f; if(m==3)return i%6==0?-12.f:i%6==1?12.f:i%6==2?7.f:0.f;return 0; }
 void processBlock(AudioBuffer<float>& b,MidiBuffer&) override {
  ScopedNoDenormals no; if(ring.empty())return; auto n=b.getNumSamples();auto channels=getTotalNumInputChannels();auto* left=b.getWritePointer(0);auto* right=b.getNumChannels()>1?b.getWritePointer(1):nullptr;
  for(size_t i=0;i<10;++i)smooth[i].setTargetValue(params[i]->load()); int requested=roundToInt(harmony->load()); if(requested!=mode){previousMode=mode;mode=requested;modeFade=0;}
  auto rp=reverb.getParameters();rp.roomSize=.72f;rp.damping=.55f;rp.width=1;rp.dryLevel=1;rp.wetLevel=0; // wet level set per block below
  rp.wetLevel=.5f*params[7]->load()/100.f;rp.dryLevel=1.f;reverb.setParameters(rp);
  const float window=.046f*rate, hpA=std::exp(-2*pi*125/rate), fastA=std::exp(-1.f/(.004f*rate)), slowA=std::exp(-1.f/(.07f*rate));
  for(int s=0;s<n;++s){float l=left[s],r=channels>1&&right?right[s]:l,x=.5f*(l+r);ring[write]=x;float a=std::abs(x);fast=fastA*fast+(1-fastA)*a;slow=slowA*slow+(1-slowA)*a;env+=(a-env)*(a>env?.008f:.001f);
   float count=smooth[0].getNextValue(),human=smooth[1].getNextValue()*.01f,width=smooth[2].getNextValue()*.01f,detune=smooth[3].getNextValue(),timing=smooth[4].getNextValue(),tone=smooth[5].getNextValue()*.01f,follow=smooth[6].getNextValue()*.01f; smooth[7].getNextValue();float mix=smooth[8].getNextValue()*.01f,level=Decibels::decibelsToGain(smooth[9].getNextValue());
   modeFade=jmin(1.f,modeFade+1.f/(.09f*rate));float wl=0,wr=0,norm=0;float transient=jlimit(0.f,1.f,(fast-slow)/(slow+.005f));
   for(int i=0;i<32;++i){auto& v=voices[(size_t)i];float target=jlimit(0.f,1.f,count-(float)i);v.active+=(target-v.active)*.002f; if(v.active<.00001f&&target==0)continue; v.lfo+=2*pi*v.speed/rate;if(v.lfo>2*pi)v.lfo-=2*pi;
    float semis=interval(previousMode,i)+(interval(mode,i)-interval(previousMode,i))*modeFade; float ratio=std::pow(2.f,(semis+(v.cents*detune+std::sin(v.lfo)*human*7.f)/100.f)/12.f);v.phase+=(1-ratio)/window;v.phase-=std::floor(v.phase);float q=v.phase+.5f;q-=std::floor(q);float w=.5f-.5f*std::cos(2*pi*v.phase);float base=rate*(.006f+.001f*timing*v.delay*(.45f+.55f*human));float y=w*read(base+v.phase*window)+(1-w)*read(base+q*window);
    float cutoff= jlimit(800.f,12000.f,4200.f+tone*2800.f+v.colour*human*1200.f);float k=1-std::exp(-2*pi*cutoff/rate);v.low+=k*(y-v.low);v.presence+=(1-std::exp(-2*pi*1100/rate))*(v.low-v.presence);y=v.low+(v.low-v.presence)*(.15f*tone+.15f*v.colour*human);float pan=v.pan*width;float g=v.gain*v.active*(1+.12f*human*std::sin(v.lfo+1.4f));wl+=y*g*std::sqrt(.5f*(1-pan));wr+=y*g*std::sqrt(.5f*(1+pan));norm+=v.active;
   }
   float scale=1.35f/std::sqrt(jmax(2.f,norm)); wl*=scale;wr*=scale;float gate=jlimit(0.f,1.f,env/.003f);float adapt=(1-.65f*follow*transient)*(.3f+.7f*gate);wl*=adapt;wr*=adapt;
   float wet[2]={wl,wr};for(int c=0;c<2;++c){float z=hpA*(wetHP[(size_t)c]+wet[c]-wetPrev[(size_t)c]);wetPrev[(size_t)c]=wet[c];wetHP[(size_t)c]=z;wet[c]=z;}
   reverb.processStereo(&wet[0],&wet[1],1);float dry=1.f-mix;float outL=level*(dry*l+mix*wet[0]),outR=level*(dry*r+mix*wet[1]);left[s]=right?outL:.5f*(outL+outR);if(right)right[s]=outR;write=(write+1)%ring.size();
  }
 }
 bool hasEditor() const override{return true;} AudioProcessorEditor* createEditor() override;
 void getStateInformation(MemoryBlock& dest) override {if(auto xml=state.copyState().createXml())copyXmlToBinary(*xml,dest);}
 void setStateInformation(const void* data,int bytes) override {if(auto xml=getXmlFromBinary(data,bytes))if(xml->hasTagName(state.state.getType()))state.replaceState(ValueTree::fromXml(*xml));}
private:
 std::array<std::atomic<float>*,10> params{};std::atomic<float>* harmony=nullptr;std::array<SmoothedValue<float>,10> smooth;std::array<Voice,32> voices;std::vector<float> ring;size_t write=0;float rate=44100,env=0,fast=0,slow=0,modeFade=1;int mode=0,previousMode=0;std::array<float,2> wetHP{},wetPrev{};Reverb reverb;
};
class Skin final:public LookAndFeel_V4 {
public: Skin(){setColour(Slider::textBoxTextColourId,Colour(0xffe6dfd0));setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);setColour(Slider::textBoxBackgroundColourId,Colours::transparentBlack);setColour(ComboBox::backgroundColourId,Colour(0xff292b2e));setColour(ComboBox::textColourId,Colour(0xffe6dfd0));setColour(ComboBox::outlineColourId,Colour(0xff44464a));}
 void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float start,float end,Slider&) override {auto r=Rectangle<float>((float)x,(float)y,(float)w,(float)h).reduced(9);float rad=jmin(r.getWidth(),r.getHeight())*.5f;auto c=r.getCentre();Path track;track.addCentredArc(c.x,c.y,rad,rad,0,start,end,true);g.setColour(Colour(0xff3d4145));g.strokePath(track,PathStrokeType(2.5f));Path active;active.addCentredArc(c.x,c.y,rad,rad,0,start,start+pos*(end-start),true);g.setColour(Colour(0xffd8c8a9));g.strokePath(active,PathStrokeType(3));g.setGradientFill(ColourGradient(Colour(0xff35383c),c.x,c.y-rad,Colour(0xff17191b),c.x,c.y+rad,false));g.fillEllipse(Rectangle<float>(rad*1.65f,rad*1.65f).withCentre(c));g.setColour(Colour(0xffeee6d4));float a=start+pos*(end-start);g.drawLine(c.x+std::sin(a)*rad*.46f,c.y-std::cos(a)*rad*.46f,c.x+std::sin(a)*rad*.72f,c.y-std::cos(a)*rad*.72f,2.4f);}
};
class Editor final:public AudioProcessorEditor {
public:
 explicit Editor(Choir& p):AudioProcessorEditor(p){setLookAndFeel(&skin);for(size_t i=0;i<10;++i){auto& s=knobs[i];s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(Slider::TextBoxBelow,false,78,20);s.setRotaryParameters(pi*1.25f,pi*2.75f,true);addAndMakeVisible(s);labels[i].setText(String(specs[i].name).toUpperCase(),dontSendNotification);labels[i].setJustificationType(Justification::centred);labels[i].setColour(Label::textColourId,Colour(0xffa5a6a4));labels[i].setFont(Font(11.f));addAndMakeVisible(labels[i]);attachments[i]=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,specs[i].id,s);}
  harmony.addItemList(StringArray{"Unison","Octaves","Fifths","Open choir"},1);addAndMakeVisible(harmony);ha=std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,"harmony",harmony);setSize(720,440);}
 ~Editor() override {setLookAndFeel(nullptr);}
 void paint(Graphics& g) override {g.fillAll(Colour(0xff141618));g.setColour(Colour(0xff8e918f));g.setFont(12.f);g.drawText("N O I R N U I T   /   A U D I O",28,17,350,18,Justification::centredLeft);g.setColour(Colour(0xffeee6d4));g.setFont(34.f);g.drawText("C H O I R",26,35,360,46,Justification::centredLeft);g.setFont(11.f);g.drawText("VOCAL ENSEMBLE   /   V1.0",425,22,266,25,Justification::centredRight);for(int j=0;j<9;++j){Path p;for(int x=0;x<270;++x){float a=(float)x/269.f;float y=64+std::sin(a*20+j*.5f)*std::sin(a*pi)*(4+j*1.5f);if(x==0)p.startNewSubPath(422.f+x,y);else p.lineTo(422.f+x,y);}g.setColour(Colour(0xffc7b797).withAlpha(.12f+j*.045f));g.strokePath(p,PathStrokeType(.8f));}g.setColour(Colour(0xff26292c));g.fillRoundedRectangle(20,99,680,279,12);g.setColour(Colour(0xff414449));g.drawHorizontalLine(238,35,685);g.setColour(Colour(0xffa5a6a4));g.setFont(12.f);g.drawText("HARMONY MODE",28,392,140,26,Justification::centredLeft);g.drawText("DESIGNED FOR THE LEAD",430,392,262,26,Justification::centredRight);}
 void resized() override {for(int i=0;i<10;++i){int x=30+(i%5)*132,y=108+(i/5)*139;labels[(size_t)i].setBounds(x,y,132,21);knobs[(size_t)i].setBounds(x+12,y+21,108,102);}harmony.setBounds(166,392,180,28);}
private: Skin skin;std::array<Slider,10> knobs;std::array<Label,10> labels;ComboBox harmony;std::array<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>,10> attachments;std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> ha;
};
AudioProcessorEditor* Choir::createEditor(){return new Editor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Choir();}
