#pragma once
#include "timeline.hpp"
#include "passage.hpp"
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>
#include <functional>
class AudioTimelinePanel final:public juce::Component,private juce::Timer {
 using Spec=orion::ClipSpec;using Edit=orion::TimelineEdit;
 std::vector<Spec> clips;std::vector<std::string> names;std::vector<bool> committed;
 int bars;double bpm;int selected=-1,cursor=0,first=0,span=16,grid=1,rangeStart=0,rangeEnd=16;bool includeArchived=true;
 std::function<std::vector<Spec>(size_t,Edit,int)> edit;
 std::function<void(int,int,int,bool)> audition;
 std::function<std::pair<bool,double>()> position; // valid snapshot, playback position in steps or -1
 juce::AudioFormatManager formats;juce::AudioThumbnailCache cache{16};
 std::map<std::string,std::unique_ptr<juce::AudioThumbnail>> thumbnails;
 std::vector<orion::TimelineLane> lanes;
 juce::Slider zoom,scroll;juce::ToggleButton archive{"Show archived takes"};
 juce::ToggleButton repeatPassage{"Repeat with pre-roll"};juce::TextButton fromCursor{"Play from cursor"},markStart{"Set start"},markEnd{"Set end"},playRange{"Audition range"},stopRange{"Stop / return"};juce::ComboBox snap;juce::Label zoomLabel,scrollLabel,detail,status;juce::TextButton undo{"Undo"},redo{"Redo"},duplicate{"Duplicate to cursor"},remove{"Remove reference"},fadeIn{"Fade in to cursor"},fadeOut{"Fade out from cursor"},previews{"Load waveforms"},trimStart{"Trim start to cursor"},trimEnd{"Trim end to cursor"},split{"Split at cursor"},move{"Move to cursor"};
 static constexpr int header=34,labelWidth=150,rowHeight=56;
 struct Canvas final:juce::Component{
  AudioTimelinePanel& p;int dragIndex=-1,dragStart=0;Edit dragMode=Edit::Move;std::vector<std::pair<size_t,juce::Rectangle<int>>> hit;
  explicit Canvas(AudioTimelinePanel& panel):p(panel){}
  double stepAt(int x)const{return p.first+double(x-labelWidth)*p.span/std::max(1,getWidth()-labelWidth);}
  int xAt(double step)const{return labelWidth+int(std::llround((step-p.first)*std::max(1,getWidth()-labelWidth)/p.span));}
  void paint(juce::Graphics& g)override{
   g.fillAll(juce::Colour(0xff181e1c));hit.clear();auto all=getLocalBounds();auto clipArea=g.getClipBounds();g.setFont(juce::FontOptions(12.f));
   g.setColour(juce::Colour(0xff303c34));g.fillRect(0,0,getWidth(),header);
   int interval=p.span>512?64:p.span>128?32:16;
   for(int k=(p.first/interval)*interval;k<=p.first+p.span;k+=interval){int x=xAt(k);if(x<labelWidth||x>=getWidth())continue;g.setColour(juce::Colour(0xff4c5b50));g.drawVerticalLine(x,float(header),float(getHeight()));g.setColour(juce::Colours::lightgrey);g.drawText("Bar "+juce::String(k/16+1),x+3,0,72,header,juce::Justification::centredLeft);}
   for(size_t row=0;row<p.lanes.size();row++){int y=header+int(row)*rowHeight;auto& lane=p.lanes[row];int track=lane.track;
    g.setColour(juce::Colour(0xff26322b));g.fillRect(0,y,labelWidth-2,rowHeight-2);
    auto name=track<int(p.names.size())&&!p.names[track].empty()?juce::String(p.names[track]):"Track "+juce::String(track+1);g.setColour(juce::Colours::lightgrey);g.drawFittedText(name,8,y+5,labelWidth-16,23,juce::Justification::centredLeft,1);g.drawText(p.committed[track]?"Committed":"Live source",8,y+27,labelWidth-16,19,juce::Justification::centredLeft);
    for(auto i:lane.clips){auto& c=p.clips[i];double a=std::max(double(c.step),double(p.first)),b=std::min(orion::clipEndStep(c,p.bpm),double(p.first+p.span));if(b<=a)continue;
     int x=xAt(a),w=std::max(2,xAt(b)-x);auto area=juce::Rectangle<int>(x,y+3,w,rowHeight-6);hit.push_back({i,area});
     bool sounding=!c.take||(c.active&&p.committed[track]);g.setColour(juce::Colour(c.take?(sounding?0xff476b58:0xff505052):0xff486778));g.fillRoundedRectangle(area.toFloat(),3);
     if(auto it=p.thumbnails.find(c.path);it!=p.thumbnails.end()){g.setColour(juce::Colour(0xffc1d1c4));double start=c.offset+(a-c.step)*15./p.bpm,end=c.offset+(b-c.step)*15./p.bpm;it->second->drawChannels(g,area.withTrimmedTop(17).reduced(1),start,end,1.f);}
     g.setColour(juce::Colours::white);auto name=juce::File(juce::String(c.path)).getFileNameWithoutExtension();g.drawFittedText((c.take?(c.active?"TAKE ":"ARCHIVE "):"")+name,area.reduced(3).removeFromTop(15),juce::Justification::centredLeft,1);
     if(int(i)==p.selected){g.setColour(juce::Colour(0xffd8b772));g.drawRoundedRectangle(area.toFloat(),3,2);if(!c.take){int left=xAt(c.step),right=xAt(orion::clipEndStep(c,p.bpm)),fi=xAt(c.step+c.fadeIn*p.bpm/15.),fo=xAt(orion::clipEndStep(c,p.bpm)-c.fadeOut*p.bpm/15.);juce::Graphics::ScopedSaveState saved(g);g.reduceClipRegion(area);g.drawLine(float(left),float(area.getBottom()-2),float(fi),float(area.getY()+3),1.5f);g.drawLine(float(fo),float(area.getY()+3),float(right),float(area.getBottom()-2),1.5f);g.fillEllipse(float(fi-4),float(area.getY()+1),8,8);g.fillEllipse(float(fo-4),float(area.getY()+1),8,8);}}
    }
   }
   if(p.rangeEnd>p.rangeStart){int a=std::clamp(xAt(p.rangeStart),labelWidth,getWidth()),b=std::clamp(xAt(p.rangeEnd),labelWidth,getWidth());g.setColour(juce::Colour(0x28d8b772));g.fillRect(a,0,std::max(0,b-a),getHeight());g.setColour(juce::Colour(0xffa98f55));g.drawVerticalLine(a,0,float(getHeight()));g.drawVerticalLine(b,0,float(getHeight()));}
   g.setColour(juce::Colour(0xffd8b772));int x=xAt(p.cursor);if(x>=labelWidth&&x<getWidth())g.drawVerticalLine(x,0,float(getHeight()));
   auto pos=p.position();if(pos.first&&pos.second>=0){x=xAt(pos.second);if(x>=labelWidth&&x<getWidth()){g.setColour(juce::Colour(0xffe28b77));g.drawVerticalLine(x,0,float(getHeight()));}}
  }
  void mouseDown(const juce::MouseEvent& e)override{
   if(e.x<labelWidth)return;p.cursor=orion::snapTimelineStep(stepAt(e.x),p.grid,p.bars*16);dragIndex=-1;dragStart=e.x;dragMode=Edit::Move;
   for(auto it=hit.rbegin();it!=hit.rend();++it)if(it->second.contains(e.getPosition())){p.selected=int(it->first);dragIndex=p.selected;auto& c=p.clips[it->first];if(!c.take&&e.y<=it->second.getY()+11){int fi=xAt(c.step+c.fadeIn*p.bpm/15.),fo=xAt(orion::clipEndStep(c,p.bpm)-c.fadeOut*p.bpm/15.);if(std::abs(e.x-fi)<=7)dragMode=Edit::FadeIn;else if(std::abs(e.x-fo)<=7)dragMode=Edit::FadeOut;}break;}
   p.updateDetail();repaint();
  }
  void mouseUp(const juce::MouseEvent& e)override{if(dragIndex>=0&&std::abs(e.x-dragStart)>5){auto& c=p.clips[size_t(dragIndex)];p.cursor=orion::snapTimelineStep(dragMode==Edit::Move?c.step+double(e.x-dragStart)*p.span/std::max(1,getWidth()-labelWidth):stepAt(e.x),p.grid,p.bars*16);p.run(dragMode);}dragIndex=-1;}
 } canvas{*this};
 juce::Viewport viewport;
 void rebuild(){lanes=orion::timelineLanes(clips,int(committed.size()),bpm,includeArchived);canvas.setSize(std::max(1,viewport.getWidth()-20),header+int(lanes.size())*rowHeight);canvas.repaint();}
 void updateScroll(){span=int(zoom.getValue())*16;scroll.setRange(0,std::max(1,bars*16-span),1);scroll.setEnabled(span<bars*16);first=std::clamp(int(scroll.getValue()),0,std::max(0,bars*16-span));scroll.setValue(first,juce::dontSendNotification);canvas.repaint();}
 void updateDetail(){juce::String msg="Edit cursor: bar "+juce::String(cursor/16+1)+" / step "+juce::String(cursor%16+1)+" | "+juce::String(cursor*15./bpm,3)+" s";
  bool valid=selected>=0&&selected<int(clips.size());if(valid){auto& c=clips[size_t(selected)];msg<<" | "<<juce::File(juce::String(c.path)).getFileName()<<" | "<<juce::String(c.length,3)<<" s"<<(c.take?" | Protected performance take":"");}
  detail.setText(msg,juce::dontSendNotification);for(auto* b:{&trimStart,&trimEnd,&split,&move,&duplicate,&remove,&fadeIn,&fadeOut})b->setEnabled(valid&&!clips[size_t(selected)].take);}
 void run(Edit mode){bool history=mode==Edit::Undo||mode==Edit::Redo;if(selected<0&&!history)return;try{clips=edit(size_t(std::max(0,selected)),mode,cursor);if(history||mode==Edit::Remove)selected=-1;else if(mode==Edit::Duplicate)selected=int(clips.size())-1;rebuild();updateDetail();status.setText("Clip metadata updated; original WAV unchanged.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
 void runAudition(int mode){try{if(mode==0){audition(0,0,0,false);cursor=0;updateDetail();status.setText("Stopped; returned to start.",juce::dontSendNotification);}else{int a=mode==1?cursor:rangeStart,b=mode==1?bars*16:rangeEnd;orion::validatePassage({a,b,repeatPassage.getToggleState()},bars*16);audition(1,a,b,mode==2&&repeatPassage.getToggleState());status.setText("Audition started: earlier material is processed silently in real time.",juce::dontSendNotification);}canvas.repaint();}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
 void loadPreviews(){if(position().second>=0){status.setText("Stop playback before loading waveforms.",juce::dontSendNotification);return;}for(auto& c:clips){if(thumbnails.count(c.path))continue;juce::File f(juce::String(c.path));if(!f.existsAsFile())continue;auto thumb=std::make_unique<juce::AudioThumbnail>(4096,formats,cache);thumb->setSource(new juce::FileInputSource(f));thumbnails.emplace(c.path,std::move(thumb));}status.setText("Waveform previews load in the background. Stop recording before opening this window.",juce::dontSendNotification);}
 void timerCallback()override{auto state=position();if(!state.first){status.setText("Session changed; reopen timeline.",juce::dontSendNotification);for(auto* b:{&trimStart,&trimEnd,&split,&move,&previews,&undo,&redo,&duplicate,&remove,&fadeIn,&fadeOut,&fromCursor,&markStart,&markEnd,&playRange,&stopRange})b->setEnabled(false);stopTimer();return;}canvas.repaint();}
 public:
 AudioTimelinePanel(std::vector<Spec> c,std::vector<std::string> n,std::vector<bool> active,int count,double tempo,std::function<std::vector<Spec>(size_t,Edit,int)> e,std::function<std::pair<bool,double>()> p,std::function<void(int,int,int,bool)> a):clips(std::move(c)),names(std::move(n)),committed(std::move(active)),bars(count),bpm(tempo),edit(std::move(e)),audition(std::move(a)),position(std::move(p)){
  formats.registerBasicFormats();for(auto* v:std::array<juce::Component*,26>{&zoom,&scroll,&archive,&zoomLabel,&scrollLabel,&detail,&status,&previews,&trimStart,&trimEnd,&split,&move,&viewport,&snap,&undo,&redo,&duplicate,&remove,&fadeIn,&fadeOut,&fromCursor,&markStart,&markEnd,&playRange,&stopRange,&repeatPassage})addAndMakeVisible(*v);
  viewport.setViewedComponent(&canvas,false);viewport.setScrollBarsShown(true,false);zoomLabel.setText("Visible bars",juce::dontSendNotification);scrollLabel.setText("Scroll (steps)",juce::dontSendNotification);
  for(auto* sl:{&zoom,&scroll}){sl->setSliderStyle(juce::Slider::LinearHorizontal);sl->setTextBoxStyle(juce::Slider::TextBoxRight,false,65,24);}
  zoom.setRange(1,std::max(2,bars),1);zoom.setValue(bars,juce::dontSendNotification);zoom.setEnabled(bars>1);zoom.onValueChange=[this]{updateScroll();};scroll.onValueChange=[this]{updateScroll();};
  archive.setToggleState(true,juce::dontSendNotification);archive.onClick=[this]{includeArchived=archive.getToggleState();rebuild();};
  previews.onClick=[this]{loadPreviews();};trimStart.onClick=[this]{run(Edit::TrimStart);};trimEnd.onClick=[this]{run(Edit::TrimEnd);};split.onClick=[this]{run(Edit::Split);};move.onClick=[this]{run(Edit::Move);};undo.onClick=[this]{run(Edit::Undo);};redo.onClick=[this]{run(Edit::Redo);};duplicate.onClick=[this]{run(Edit::Duplicate);};remove.onClick=[this]{run(Edit::Remove);};fadeIn.onClick=[this]{run(Edit::FadeIn);};fadeOut.onClick=[this]{run(Edit::FadeOut);};snap.addItem("Snap: 1/16",1);snap.addItem("Snap: 1/8",2);snap.addItem("Snap: 1/4",4);snap.addItem("Snap: bar",16);snap.setSelectedId(1,juce::dontSendNotification);snap.onChange=[this]{grid=snap.getSelectedId();};
  rangeEnd=bars*16;markStart.onClick=[this]{rangeStart=cursor;canvas.repaint();status.setText("Range start: step "+juce::String(rangeStart),juce::dontSendNotification);};markEnd.onClick=[this]{rangeEnd=cursor;canvas.repaint();status.setText("Range end: step "+juce::String(rangeEnd),juce::dontSendNotification);};fromCursor.onClick=[this]{runAudition(1);};playRange.onClick=[this]{runAudition(2);};stopRange.onClick=[this]{runAudition(0);};
  setSize(1080,700);updateScroll();updateDetail();rebuild();startTimerHz(5);
 }
 void resized()override{auto r=getLocalBounds().reduced(10);auto a=r.removeFromTop(34);zoomLabel.setBounds(a.removeFromLeft(90));zoom.setBounds(a.removeFromLeft(235));scrollLabel.setBounds(a.removeFromLeft(105));scroll.setBounds(a.removeFromLeft(245));archive.setBounds(a.removeFromLeft(170));previews.setBounds(a);detail.setBounds(r.removeFromTop(32));status.setBounds(r.removeFromBottom(32));auto b=r.removeFromBottom(40);for(auto* x:{&move,&trimStart,&trimEnd,&split})x->setBounds(b.removeFromLeft(b.getWidth()/(x==&move?4:x==&trimStart?3:x==&trimEnd?2:1)).reduced(3));auto c=r.removeFromBottom(40);int remaining=7;for(auto* v:std::initializer_list<juce::Component*>{&undo,&redo,&duplicate,&remove,&fadeIn,&fadeOut,&snap})v->setBounds(c.removeFromLeft(c.getWidth()/remaining--).reduced(3));auto d=r.removeFromBottom(40);int controls=6;for(auto* v:std::initializer_list<juce::Component*>{&fromCursor,&markStart,&markEnd,&playRange,&stopRange,&repeatPassage})v->setBounds(d.removeFromLeft(d.getWidth()/controls--).reduced(3));viewport.setBounds(r);rebuild();}
};
