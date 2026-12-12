#pragma once
#include "take_comp.hpp"
#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>
#include <map>
class TakeCompPanel final:public juce::Component,private juce::Timer {
 std::vector<orion::ClipSpec> clips;std::vector<size_t> candidates;std::vector<orion::CompPassage> recipe;
 int steps;size_t base=0;bool hasBase=false;
 juce::ComboBox baseChoice,passages;juce::Slider fade;juce::TextButton remove{"Remove passage"},clear{"Clear recipe"},render{"Render inactive comp"},load{"Load waveforms"};juce::Label hint,status;
 juce::AudioFormatManager formats;juce::AudioThumbnailCache cache{12};std::map<size_t,std::unique_ptr<juce::AudioThumbnail>> thumbs;
 std::function<void(size_t,std::vector<orion::CompPassage>)> commit;std::function<bool()> valid;
 static constexpr int left=200,head=30,height=58;
 struct Canvas final:juce::Component{
  TakeCompPanel& p;int start=-1,end=-1,row=-1;explicit Canvas(TakeCompPanel& panel):p(panel){}
  int xpos(int step)const{return left+int(double(step)*std::max(1,getWidth()-left)/p.steps);}
  int stepAt(int x)const{return std::clamp(int(std::llround(double(x-left)*p.steps/std::max(1,getWidth()-left))),0,p.steps);}
  void paint(juce::Graphics& g)override{
   g.fillAll(juce::Colour(0xff181e1c));g.setFont(juce::FontOptions(12.f));auto bounds=g.getClipBounds();
   for(int st=0;st<=p.steps;st+=p.steps>512?64:p.steps>128?32:16){int x=xpos(st);g.setColour(juce::Colour(0xff48584d));g.drawVerticalLine(x,0,float(getHeight()));g.setColour(juce::Colours::lightgrey);g.drawText("Bar "+juce::String(st/16+1),x+2,0,65,head,juce::Justification::centredLeft);}
   for(size_t i=0;i<p.candidates.size();i++){auto id=p.candidates[i];int y=head+int(i)*height;if(y+height<bounds.getY()||y>bounds.getBottom())continue;auto& c=p.clips[id];g.setColour(juce::Colour(id==p.base?0xff526f5b:0xff36463d));g.fillRect(0,y,left-3,height-2);g.setColour(juce::Colours::white);g.drawFittedText(juce::String(id==p.base?"BASE | ":"TAKE | ")+juce::File(juce::String(c.path)).getFileName(),5,y+3,left-10,25,juce::Justification::centredLeft,1);g.drawText(juce::String(c.date)+(c.batch.empty()?"":" | batch"),5,y+28,left-10,20,juce::Justification::centredLeft);
    auto area=juce::Rectangle<int>(left,y+2,std::max(1,getWidth()-left),height-4);g.setColour(juce::Colour(0xff40574b));g.fillRect(area);
    if(auto it=p.thumbs.find(id);it!=p.thumbs.end()){g.setColour(juce::Colour(0xffaebfb2));it->second->drawChannels(g,area,0,c.length,1.f);}
    for(auto& r:p.recipe)if(r.donor==id){int a=xpos(r.range.firstStep),b=xpos(r.range.lastStep);g.setColour(juce::Colour(0x80c2a56b));g.fillRect(a,y+2,std::max(1,b-a),height-4);g.setColour(juce::Colour(0xffdfc48a));g.drawRect(a,y+2,std::max(1,b-a),height-4);}
    if(row==int(i)&&start>=0&&end>=0){int a=xpos(std::min(start,end)),b=xpos(std::max(start,end));g.setColour(juce::Colour(0x90a9c2ae));g.fillRect(a,y+2,std::max(1,b-a),height-4);}
   }
  }
  void mouseDown(const juce::MouseEvent& e)override{if(e.x<left||e.y<head)return;int i=(e.y-head)/height;if(i>=int(p.candidates.size())||p.candidates[size_t(i)]==p.base)return;row=i;start=end=stepAt(e.x);repaint();}
  void mouseDrag(const juce::MouseEvent& e)override{if(row>=0){end=stepAt(e.x);repaint();}}
  void mouseUp(const juce::MouseEvent& e)override{if(row<0)return;end=stepAt(e.x);auto donor=p.candidates[size_t(row)];auto a=std::min(start,end),b=std::max(start,end);row=-1;start=end=-1;if(a<b)p.add(donor,a,b);repaint();}
 } canvas{*this};
 juce::Viewport viewport;
 void refresh(){passages.clear(juce::dontSendNotification);for(size_t i=0;i<recipe.size();i++){auto& r=recipe[i];passages.addItem("Steps "+juce::String(r.range.firstStep)+"-"+juce::String(r.range.lastStep)+" | take "+juce::String(int(r.donor+1)),int(i+1));}if(!recipe.empty())passages.setSelectedId(int(recipe.size()),juce::dontSendNotification);render.setEnabled(hasBase&&!recipe.empty());remove.setEnabled(!recipe.empty());canvas.repaint();}
 void add(size_t donor,int a,int b){try{if(!valid())throw std::runtime_error("Session changed; reopen comp editor");if(!orion::sameTakeTracks(orion::takeMembers(clips,base),orion::takeMembers(clips,donor)))throw std::runtime_error("Donor batch has different channel membership");orion::insertCompPassage(recipe,{donor,{a,b,fade.getValue()}},steps);refresh();status.setText("Passage added; original audio unchanged.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
 void timerCallback()override{if(!valid()){status.setText("Session changed; reopen comp editor.",juce::dontSendNotification);render.setEnabled(false);load.setEnabled(false);stopTimer();return;}canvas.repaint();}
 public:
 TakeCompPanel(std::vector<orion::ClipSpec> s,int track,int n,std::function<void(size_t,std::vector<orion::CompPassage>)> fn,std::function<bool()> check):clips(std::move(s)),steps(n),commit(std::move(fn)),valid(std::move(check)){
  formats.registerBasicFormats();for(auto* v:std::array<juce::Component*,10>{&baseChoice,&passages,&fade,&remove,&clear,&render,&load,&hint,&status,&viewport})addAndMakeVisible(*v);
  viewport.setViewedComponent(&canvas,false);viewport.setScrollBarsShown(true,false);
  for(size_t i=0;i<clips.size();i++)if(clips[i].take&&clips[i].track==track){candidates.push_back(i);baseChoice.addItem(juce::String(int(i+1))+" | "+juce::File(juce::String(clips[i].path)).getFileName()+(clips[i].batch.empty()?"":" [batch]"),int(i+1));if(!hasBase||clips[i].active){base=i;hasBase=true;}}
  if(hasBase)baseChoice.setSelectedId(int(base+1),juce::dontSendNotification);
  baseChoice.onChange=[this]{if(baseChoice.getSelectedId()>0){base=size_t(baseChoice.getSelectedId()-1);recipe.clear();refresh();}};
  fade.setRange(0,.5,.001);fade.setValue(.02);fade.setSliderStyle(juce::Slider::LinearHorizontal);fade.setTextBoxStyle(juce::Slider::TextBoxRight,false,90,24);fade.setTextValueSuffix(" s");
  hint.setText("Choose base take; drag a passage on a donor lane. Fade setting applies to newly drawn passages.",juce::dontSendNotification);
  remove.onClick=[this]{int i=passages.getSelectedId()-1;if(i>=0&&i<int(recipe.size())){recipe.erase(recipe.begin()+i);refresh();}};clear.onClick=[this]{recipe.clear();refresh();};
  load.onClick=[this]{if(!valid())return;for(auto i:candidates){if(thumbs.count(i))continue;juce::File f(juce::String(clips[i].path));if(!f.existsAsFile())continue;auto t=std::make_unique<juce::AudioThumbnail>(4096,formats,cache);t->setSource(new juce::FileInputSource(f));thumbs.emplace(i,std::move(t));}status.setText("Loading waveform previews.",juce::dontSendNotification);};
  render.onClick=[this]{try{if(!valid())throw std::runtime_error("Session changed; reopen comp editor");commit(base,recipe);status.setText("Choose a parent folder for the new comp.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
  setSize(1120,660);refresh();startTimerHz(4);
 }
 void resized()override{auto r=getLocalBounds().reduced(12);hint.setBounds(r.removeFromTop(34));auto a=r.removeFromTop(36);baseChoice.setBounds(a.removeFromLeft(a.getWidth()/2).reduced(2));fade.setBounds(a.removeFromLeft(a.getWidth()*2/3).reduced(2));load.setBounds(a.reduced(2));status.setBounds(r.removeFromBottom(34));auto b=r.removeFromBottom(40);passages.setBounds(b.removeFromLeft(b.getWidth()/2).reduced(2));int remaining=3;for(auto* v:{&remove,&clear,&render})v->setBounds(b.removeFromLeft(b.getWidth()/remaining--).reduced(2));viewport.setBounds(r);canvas.setSize(std::max(1,r.getWidth()-20),head+int(candidates.size())*height);}
};
