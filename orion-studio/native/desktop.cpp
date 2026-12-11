#include "engine.hpp"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <fstream>
#include <memory>

class Player final : public juce::AudioAppComponent, private juce::Timer {
 juce::TextButton open{"Open native session"},play{"Play"},stop{"Stop"},settings{"Audio device"};
 juce::Label title,info;std::unique_ptr<juce::FileChooser> chooser;
 std::unique_ptr<orion::Engine> engine=std::make_unique<orion::Engine>();
 orion::Session session;bool loaded=false;double sampleRate=48000;
 juce::CriticalSection lock;
 public:
 Player(){setSize(660,240);setLookAndFeel(nullptr);for(auto* b:{&open,&play,&stop,&settings})addAndMakeVisible(*b);addAndMakeVisible(title);addAndMakeVisible(info);
 title.setText("ORION / NATIVE PREVIEW 0.6",juce::dontSendNotification);title.setFont(juce::FontOptions(22.f));info.setText("Export a Native session from ORION Studio in your browser.",juce::dontSendNotification);info.setJustificationType(juce::Justification::centredLeft);
 play.setEnabled(false);stop.setEnabled(false);
 open.onClick=[this]{chooser=std::make_unique<juce::FileChooser>("Open ORION render session",juce::File(),"*.orion-render");chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<Player>(this)](const juce::FileChooser& f){if(!safe)return;auto file=f.getResult();if(!file.existsAsFile())return;try{std::ifstream in(file.getFullPathName().toStdString());auto s=orion::readSession(in);safe->install(std::move(s));safe->info.setText(file.getFileName()+" loaded",juce::dontSendNotification);}catch(const std::exception& ex){safe->info.setText(juce::String(ex.what()),juce::dontSendNotification);}});};
 play.onClick=[this]{const juce::ScopedLock l(lock);if(loaded)engine->start();};stop.onClick=[this]{const juce::ScopedLock l(lock);engine->stop();};
 settings.onClick=[this]{juce::DialogWindow::LaunchOptions o;o.content.setOwned(new juce::AudioDeviceSelectorComponent(deviceManager,0,0,1,2,false,false,true,false));o.content->setSize(500,350);o.dialogTitle="Audio output";o.dialogBackgroundColour=juce::Colour(0xff222b28);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();};
 setAudioChannels(0,2);startTimerHz(5);}
 ~Player() override {stopTimer();shutdownAudio();}
 void install(orion::Session s){auto candidate=std::make_unique<orion::Engine>();candidate->load(s,sampleRate);{const juce::ScopedLock l(lock);engine.swap(candidate);session=std::move(s);loaded=true;}play.setEnabled(true);stop.setEnabled(true);}
 void prepareToPlay(int,double sr) override {const juce::ScopedLock l(lock);sampleRate=sr;if(loaded)engine->load(session,sr);}
 void releaseResources() override {const juce::ScopedLock l(lock);engine->stop();}
 void getNextAudioBlock(const juce::AudioSourceChannelInfo& b) override {b.clearActiveBufferRegion();if(b.buffer->getNumChannels()<2)return;const juce::ScopedTryLock l(lock);if(!l.isLocked()||!loaded)return;engine->process(b.buffer->getWritePointer(0,b.startSample),b.buffer->getWritePointer(1,b.startSample),b.numSamples);}
 void timerCallback() override {bool running=false;{const juce::ScopedTryLock l(lock);if(l.isLocked())running=engine->playing();}play.setButtonText(running?"Playing":"Play");}
 void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(0xff181e1c));}
 void resized() override {auto r=getLocalBounds().reduced(18);title.setBounds(r.removeFromTop(45));info.setBounds(r.removeFromTop(50));auto row=r.removeFromTop(44);open.setBounds(row.removeFromLeft(200).reduced(3));play.setBounds(row.removeFromLeft(100).reduced(3));stop.setBounds(row.removeFromLeft(100).reduced(3));settings.setBounds(row.removeFromLeft(140).reduced(3));}
};
class App final:public juce::JUCEApplication {
 struct Window:juce::DocumentWindow {Window():DocumentWindow("ORION Native Preview",juce::Colour(0xff181e1c),allButtons){setUsingNativeTitleBar(true);setContentOwned(new Player(),true);centreWithSize(getWidth(),getHeight());setVisible(true);}void closeButtonPressed()override{juce::JUCEApplication::getInstance()->systemRequestedQuit();}};
 std::unique_ptr<Window> window;
 public:const juce::String getApplicationName()override{return "ORION Native Preview";}const juce::String getApplicationVersion()override{return "0.6.0";}void initialise(const juce::String&)override{window=std::make_unique<Window>();}void shutdown()override{window.reset();}
};
START_JUCE_APPLICATION(App)
