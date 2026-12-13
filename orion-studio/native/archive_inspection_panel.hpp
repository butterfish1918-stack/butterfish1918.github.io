#pragma once
#include "archive_inspection.hpp"
#include <thread>
#include <mutex>
#include <atomic>
namespace orion {
class ArchiveInspectionPanel final:public juce::Component,private juce::Timer{
 juce::File source;ArchiveOriginal original;std::function<void(uint64_t,uint64_t)> play;std::function<void()> stop;std::thread worker;std::atomic<bool> cancelled{false},finished{false};std::atomic<int> percent{0};std::mutex mutex;std::unique_ptr<ArchiveInspection> result,view;std::string failure;
 juce::Label heading,status,range;juce::TextEditor stats;juce::Slider position,zoom;juce::TextButton listen{"Play visible range"},halt{"Stop"},analyse{"Analyse again"};
 void run(){
  try{auto r=std::make_unique<ArchiveInspection>(original.frames,original.rate);juce::WavAudioFormat wav;auto in=source.createInputStream();if(!in)throw std::runtime_error("Cannot open original");std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(in.release(),true));if(!reader||reader->usesFloatingPointData||reader->numChannels!=original.channels||reader->sampleRate!=original.rate||reader->bitsPerSample!=original.bits||uint64_t(reader->lengthInSamples)!=original.frames)throw std::runtime_error("Original metadata changed");
   juce::AudioBuffer<float> buf(2,8192);uint64_t nextProbe=0,spacing=std::max<uint64_t>(8192,original.frames/96);
   for(uint64_t pos=0;pos<original.frames;){if(cancelled)throw std::runtime_error("Analysis cancelled");int n=int(std::min<uint64_t>(8192,original.frames-pos));if(!reader->read(&buf,0,n,juce::int64(pos),true,true))throw std::runtime_error("Original read failed");auto* l=buf.getReadPointer(0);auto* right=original.channels==1?l:buf.getReadPointer(1);r->add(l,right,n);if(pos>=nextProbe){r->spectrum(l,right,n);nextProbe=pos+spacing;}pos+=uint64_t(n);percent=int(pos*100/original.frames);}
   std::lock_guard<std::mutex> guard(mutex);result=std::move(r);
  }catch(const std::exception& e){std::lock_guard<std::mutex> guard(mutex);failure=e.what();}catch(...){std::lock_guard<std::mutex> guard(mutex);failure="Unexpected analysis error";}finished=true;
 }
 void begin(){if(worker.joinable())worker.join();view.reset();{std::lock_guard<std::mutex> guard(mutex);failure.clear();result.reset();}finished=false;cancelled=false;percent=0;stats.setText("Scanning original without editing audio.",false);try{worker=std::thread([this]{run();});}catch(const std::exception& e){failure=e.what();finished=true;}repaint();}
 std::pair<uint64_t,uint64_t> window()const{uint64_t length=std::max<uint64_t>(1,uint64_t(double(original.frames)/zoom.getValue()));uint64_t first=uint64_t(double(original.frames-length)*position.getValue());return {first,std::min(original.frames,first+length)};}
 void updateRange(){auto w=window();range.setText(juce::String(double(w.first)/original.rate,2)+" – "+juce::String(double(w.second)/original.rate,2)+" s / zoom "+juce::String(zoom.getValue(),0)+"x",juce::dontSendNotification);repaint();}
 void timerCallback()override{
  analyse.setEnabled(finished);if(!finished){status.setText("Scanning "+juce::String(percent.load())+"%",juce::dontSendNotification);return;}
  if(worker.joinable())worker.join();std::lock_guard<std::mutex> guard(mutex);if(result){view=std::move(result);juce::String s;for(int ch=0;ch<int(original.channels);++ch){s<<(ch?"Right":"Left")<<" | peak "<<juce::String(ArchiveInspection::db(view->peak[ch]),1)<<" dBFS | RMS "<<juce::String(ArchiveInspection::db(view->rms(ch)),1)<<" dBFS | DC "<<juce::String(view->dc(ch)*100,4)<<"% | near full scale "<<juce::String(juce::int64(view->clipped[ch]))<<" | impulse candidates "<<juce::String(juce::int64(view->impulses[ch]))<<"\n";}if(original.channels==2)s<<"L/R RMS difference: "<<juce::String(ArchiveInspection::db(view->rms(0))-ArchiveInspection::db(view->rms(1)),2)<<" dB\n";s<<"Frequency probes (sampled windows): 50 Hz "<<juce::String(view->spectrumDb(2),1)<<" dBFS / 60 Hz "<<juce::String(view->spectrumDb(3),1)<<" dBFS. Musical bass may produce the same readings. Impulse candidates are not confirmed clicks. No crackle classification.\n";stats.setText(s,false);status.setText("Analysis complete / original unchanged.",juce::dontSendNotification);repaint();}else if(!failure.empty())status.setText(juce::String(failure),juce::dontSendNotification);
 }
 public:
 ArchiveInspectionPanel(juce::File file,ArchiveOriginal a,std::function<void(uint64_t,uint64_t)> p,std::function<void()> s):source(std::move(file)),original(std::move(a)),play(std::move(p)),stop(std::move(s)){
  for(auto* c:std::array<juce::Component*,9>{&heading,&status,&range,&stats,&position,&zoom,&listen,&halt,&analyse})addAndMakeVisible(*c);
  heading.setText(juce::String(original.title)+" / ORIGINAL INSPECTION",juce::dontSendNotification);stats.setMultiLine(true);stats.setReadOnly(true);
  position.setRange(0,1,.001);zoom.setRange(1,16,1);zoom.setValue(1);for(auto* sl:{&position,&zoom}){sl->setSliderStyle(juce::Slider::LinearHorizontal);sl->setTextBoxStyle(juce::Slider::TextBoxRight,false,60,24);sl->onValueChange=[this]{updateRange();};}
  position.setTooltip("Scroll visible time range");zoom.setTooltip("Zoom waveform overview");listen.onClick=[this]{try{auto w=window();play(w.first,w.second);status.setText("Playing selected original range.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};halt.onClick=[this]{stop();status.setText("Playback stopped.",juce::dontSendNotification);};analyse.onClick=[this]{begin();};setSize(920,650);updateRange();begin();startTimerHz(5);
 }
 ~ArchiveInspectionPanel()override{stopTimer();cancelled=true;if(worker.joinable())worker.join();stop();}
 void resized()override{auto r=getLocalBounds().reduced(12);heading.setBounds(r.removeFromTop(32));r.removeFromTop(240);range.setBounds(r.removeFromTop(28));position.setBounds(r.removeFromTop(28));zoom.setBounds(r.removeFromTop(28));status.setBounds(r.removeFromBottom(32));auto a=r.removeFromBottom(36);int n=3;for(auto* b:{&listen,&halt,&analyse})b->setBounds(a.removeFromLeft(a.getWidth()/n--).reduced(2));stats.setBounds(r.reduced(2));}
 void paint(juce::Graphics& g)override{
  g.fillAll(juce::Colour(0xff181e1c));auto area=getLocalBounds().reduced(12).withTrimmedTop(32).removeFromTop(240);auto waveArea=area.removeFromTop(150).reduced(2);auto spec=area.reduced(2);g.setColour(juce::Colour(0xff101a14));g.fillRect(waveArea);g.fillRect(spec);if(!view)return;auto w=window();size_t first=size_t(w.first*archiveWaveBins/original.frames),last=std::min(archiveWaveBins,size_t((w.second*archiveWaveBins+original.frames-1)/original.frames));if(last<=first)return;float dx=float(waveArea.getWidth())/float(last-first);
  for(int ch=0;ch<int(original.channels);++ch){float h=float(waveArea.getHeight())/original.channels,mid=waveArea.getY()+h*(ch+.5f);g.setColour(juce::Colour(0xff526357));g.drawHorizontalLine(int(mid),float(waveArea.getX()),float(waveArea.getRight()));g.setColour(juce::Colour(0xffa9c3a8));for(size_t i=first;i<last;++i){auto& b=view->wave[i];if(b.low[ch]>b.high[ch])continue;float x=waveArea.getX()+float(i-first)*dx;g.drawLine(x,mid-b.high[ch]*h*.48f,x,mid-b.low[ch]*h*.48f,std::max(1.f,dx*.8f));}}
  float bar=float(spec.getWidth())/archiveFreqs.size();for(size_t i=0;i<archiveFreqs.size();++i){if(archiveFreqs[i]>=original.rate*.5)continue;float h=float(std::clamp((view->spectrumDb(i)+90)/90,0.,1.))*(spec.getHeight()-14);g.setColour(juce::Colour(i==2||i==3?0xffb9a06e:0xff769d80));g.fillRect(spec.getX()+float(i)*bar+1,spec.getBottom()-14-h,std::max(1.f,bar-2),h);if(i%3==0||i==2){g.setColour(juce::Colours::lightgrey);g.setFont(juce::FontOptions(9.f));g.drawText(juce::String(int(archiveFreqs[i])),int(spec.getX()+float(i)*bar),spec.getBottom()-14,int(bar),14,juce::Justification::centred);}}
 }
};
}
