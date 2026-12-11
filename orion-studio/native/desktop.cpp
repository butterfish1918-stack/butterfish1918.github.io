#include "engine.hpp"
#include "midi_timeline.hpp"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <fstream>
#include <memory>
#include <atomic>
#include <sstream>
#include <cstring>
#if ORION_EMBEDDED
#include <juce_gui_extra/juce_gui_extra.h>
#include <BinaryData.h>
#endif

class PluginWindow final:public juce::DocumentWindow {
 public:PluginWindow(juce::String name,juce::AudioProcessorEditor* editor):DocumentWindow(name,juce::Colour(0xff222b28),closeButton){setUsingNativeTitleBar(true);setContentOwned(editor,true);centreWithSize(getWidth(),getHeight());setVisible(true);}
 void closeButtonPressed()override{setVisible(false);}
};

#if ORION_EMBEDDED
class ComposerView final : public juce::WebBrowserComponent {
 public:
 explicit ComposerView(const Options& o):WebBrowserComponent(o){}
 bool pageAboutToLoad(const juce::String& url) override {
  const auto root=getResourceProviderRoot();
  return url==root || url==root+"index.html" || url=="about:blank";
 }
 void newWindowAttemptingToLoad(const juce::String&) override {}
};
#endif
class Player final : public juce::AudioAppComponent, private juce::Timer {
 juce::TextButton open{"Open session"},play{"Play"},stop{"Stop"},settings{"Audio device"},loadPlugin{"Load VST3"},pluginUI{"Plugin editor"},unload{"Unload plugin"},record{"Record WAV"},endRecord{"Stop recording"};
#if ORION_EMBEDDED
 std::unique_ptr<ComposerView> composer;
 void bridgeStatus(const juce::String& message){if(composer)composer->emitEventIfBrowserIsVisible("orion-status",message);}
 void setupComposer(){
  using W=juce::WebBrowserComponent;
  auto opts=W::Options{}.withBackend(W::Options::Backend::webview2)
    .withNativeIntegrationEnabled()
    .withResourceProvider([](const juce::String& path)->std::optional<W::Resource>{
      const char* data=nullptr;int size=0;juce::String mime;
      if(path=="/"||path=="/index.html"){data=BinaryData::index_html;size=BinaryData::index_htmlSize;mime="text/html; charset=utf-8";}
      else if(path=="/icon.svg"){data=BinaryData::icon_svg;size=BinaryData::icon_svgSize;mime="image/svg+xml";}
      else if(path=="/manifest.webmanifest"){data=BinaryData::manifest_webmanifest;size=BinaryData::manifest_webmanifestSize;mime="application/manifest+json";}
      else return std::nullopt;
      std::vector<std::byte> bytes(size_t(size),std::byte{0});std::memcpy(bytes.data(),data,size_t(size));
      return W::Resource{std::move(bytes),mime};
    })
    .withEventListener("orion-session",[this](juce::var payload){
      try{auto* obj=payload.getDynamicObject();if(!obj)throw std::runtime_error("Invalid session message");
        auto text=obj->getProperty("text").toString();if(text.isEmpty()||text.getNumBytesAsUTF8()>32000000)throw std::runtime_error("Invalid or oversized session");
        std::istringstream input(text.toStdString());auto s=orion::readSession(input);install(std::move(s));
        bool start=bool(obj->getProperty("play"));
        if(start){const juce::ScopedLock l(lock);resetLocked();engine->start();midi.reset();transport=true;}
        bridgeStatus(start?"Native playback started.":"Native arrangement received.");
      }catch(const std::exception& e){bridgeStatus("Native session rejected: "+juce::String(e.what()));}
    })
    .withEventListener("orion-stop",[this](juce::var){const juce::ScopedLock l(lock);resetLocked();bridgeStatus("Native playback stopped.");});
  composer=std::make_unique<ComposerView>(opts);addAndMakeVisible(*composer);composer->goToURL(W::getResourceProviderRoot());
 }
#endif
 juce::ComboBox route,trackChoice,recordSource;juce::Label title,info,pluginInfo,recordInfo,routeLabel,trackLabel,recordLabel;
 std::unique_ptr<juce::FileChooser> chooser;
 std::unique_ptr<orion::Engine> engine=std::make_unique<orion::Engine>();
 orion::Session session;bool loaded=false;double sampleRate=48000;int maxBlock=512;
 juce::CriticalSection lock;
 juce::AudioPluginFormatManager formats;std::unique_ptr<juce::AudioPluginInstance> plugin;std::unique_ptr<PluginWindow> editorWindow;
 orion::MidiTimeline midi;juce::MidiBuffer midiBuffer;juce::AudioBuffer<float> scratch;bool instrument=false,transport=false,pluginReady=false;int chosenTrack=0;
 juce::TimeSliceThread diskThread{"ORION WAV writer"};
 std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;bool recordMaster=false;int inputChannels=0;std::atomic<bool> recordingFault{false},captureActive{false};std::atomic<uint64_t> recordedFrames{0};juce::File recordingFile;
 void setInfo(juce::String s){info.setText(s,juce::dontSendNotification);}
 void updateTracks(){trackChoice.clear(juce::dontSendNotification);for(int i=0;i<int(session.tracks.size());i++)trackChoice.addItem("Track "+juce::String(i+1),i+1);chosenTrack=std::clamp(chosenTrack,0,std::max(0,int(session.tracks.size())-1));trackChoice.setSelectedId(chosenTrack+1,juce::dontSendNotification);}
 void resetLocked(){transport=false;engine->stop();midi.reset();if(plugin&&pluginReady)plugin->reset();}
 // Called with lock on control thread, not in the audio callback.
 void rebuildLocked(){
  resetLocked();if(!loaded)return;
  auto s=session;if(instrument&&plugin&&pluginReady){s.notes.erase(std::remove_if(s.notes.begin(),s.notes.end(),[&](auto& n){return n.track==chosenTrack;}),s.notes.end());midi.load(session,chosenTrack,sampleRate);}
  engine->load(std::move(s),sampleRate);
 }
 bool configurePlugin(juce::AudioPluginInstance& p,bool isInstrument){
  p.enableAllBuses();
  // Deliberately accept only simple stereo-output plugins. No sidechain or multi-out support.
  auto layout=p.getBusesLayout();
  if(layout.outputBuses.size()!=1||layout.inputBuses.size()>1)return false;
  layout.outputBuses.set(0,juce::AudioChannelSet::stereo());
  if(layout.inputBuses.size()==1)layout.inputBuses.set(0,isInstrument?juce::AudioChannelSet::disabled():juce::AudioChannelSet::stereo());
  if(!p.setBusesLayout(layout))return false;
  if(p.getTotalNumOutputChannels()!=2||p.getTotalNumInputChannels()!=(isInstrument?0:2))return false;
  p.setRateAndBufferSizeDetails(sampleRate,maxBlock);p.prepareToPlay(sampleRate,maxBlock);return true;
 }
 void installPlugin(const juce::File& file){
  if(!file.getFileName().endsWithIgnoreCase(".vst3")){setInfo("Select a trusted .vst3 file or bundle.");return;}
  {const juce::ScopedLock l(lock);resetLocked();}
  setInfo("Loading plugin in this process...");
  juce::OwnedArray<juce::PluginDescription> found;
  for(int i=0;i<formats.getNumFormats();i++){auto* fmt=formats.getFormat(i);if(fmt->getName()=="VST3")fmt->findAllTypesForFile(found,file.getFullPathName());}
  if(found.isEmpty()){setInfo("No VST3 component found.");return;}
  // Explicit single component: reject ambiguous bundles instead of silently choosing another instrument.
  if(found.size()!=1){setInfo("This preview supports one component per VST3 bundle.");return;}
  auto desc=*found[0];double rate;int block;{const juce::ScopedLock l(lock);rate=sampleRate;block=maxBlock;}
  loadPlugin.setEnabled(false);
  formats.createPluginInstanceAsync(desc,rate,block,[safe=juce::Component::SafePointer<Player>(this),desc](std::unique_ptr<juce::AudioPluginInstance> instance,const juce::String& error){
   if(!safe)return;safe->loadPlugin.setEnabled(true);
   if(!instance){safe->setInfo("VST3 load failed: "+error);return;}
   safe->editorWindow.reset();std::unique_ptr<juce::AudioPluginInstance> old;
   {const juce::ScopedLock l(safe->lock);safe->resetLocked();
    if(!safe->configurePlugin(*instance,desc.isInstrument)){safe->setInfo("Unsupported plugin bus layout: stereo output and zero (instrument) or two (effect) inputs required.");return;}
    old=std::move(safe->plugin);safe->plugin=std::move(instance);safe->instrument=desc.isInstrument;safe->pluginReady=true;safe->rebuildLocked();}
   if(old)old->releaseResources();
   safe->pluginInfo.setText(desc.name+(desc.isInstrument?" · instrument":" · master effect"),juce::dontSendNotification);
   safe->route.setSelectedId(desc.isInstrument?2:1,juce::dontSendNotification);safe->trackChoice.setEnabled(desc.isInstrument);safe->pluginUI.setEnabled(true);safe->unload.setEnabled(true);safe->setInfo("Plugin loaded. Play the session to test it.");
  });
 }
 void removePlugin(){
  editorWindow.reset();std::unique_ptr<juce::AudioPluginInstance> old;{const juce::ScopedLock l(lock);resetLocked();old=std::move(plugin);pluginReady=false;instrument=false;rebuildLocked();}
  if(old)old->releaseResources();pluginInfo.setText("No plugin loaded",juce::dontSendNotification);pluginUI.setEnabled(false);unload.setEnabled(false);trackChoice.setEnabled(false);
 }
 void beginRecording(const juce::File& f){
  if(f.exists()){setInfo("Choose a new WAV filename (existing files are not overwritten).");return;}
  double sr;bool masterSource=recordSource.getSelectedId()==2;{const juce::ScopedLock l(lock);sr=sampleRate;if(!masterSource&&inputChannels<1){setInfo("Enable an audio input in Audio device first.");return;}if(writer)return;}
  std::unique_ptr<juce::OutputStream> stream=f.createOutputStream();if(!stream){setInfo("Cannot open WAV output.");return;}
  juce::WavAudioFormat wav;
  auto out=wav.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(sr).withNumChannels(2).withBitsPerSample(24));
  if(!out){setInfo("Cannot create 24-bit WAV writer.");return;}
  auto w=std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(out.release(),diskThread,65536);
  {const juce::ScopedLock l(lock);if(sampleRate!=sr){setInfo("Audio rate changed; retry recording.");return;}writer=std::move(w);recordMaster=masterSource;recordingFile=f;recordingFault=false;recordedFrames=0;captureActive=true;}
  record.setEnabled(false);endRecord.setEnabled(true);recordSource.setEnabled(false);setInfo("Recording "+f.getFileName()+" (no input monitoring).");
 }
 void finishRecording(){
  std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> old;
  {const juce::ScopedLock l(lock);captureActive=false;old=std::move(writer);}
  if(!old)return;old.reset();record.setEnabled(true);endRecord.setEnabled(false);recordSource.setEnabled(true);
  setInfo((recordingFault.load()?"Recording interrupted; partial WAV saved: ":"WAV saved: ")+recordingFile.getFullPathName());
 }
 void capture(const float* a,const float* b,int n){
  if(!writer||recordingFault.load())return;const float* channels[2]={a,b};if(!writer->write(channels,n))recordingFault=true;else recordedFrames+=uint64_t(n);
 }
 public:
 Player(){
  setSize(820,410);setLookAndFeel(nullptr);for(auto* b:{&open,&play,&stop,&settings,&loadPlugin,&pluginUI,&unload,&record,&endRecord})addAndMakeVisible(*b);
  for(auto* l:{&title,&info,&pluginInfo,&recordInfo,&routeLabel,&trackLabel,&recordLabel})addAndMakeVisible(*l);
  for(auto* c:{&route,&trackChoice,&recordSource})addAndMakeVisible(*c);
  title.setText("ORION / NATIVE PREVIEW 0.7",juce::dontSendNotification);title.setFont(juce::FontOptions(22.f));info.setText("Open a Native session exported from ORION Studio.",juce::dontSendNotification);info.setJustificationType(juce::Justification::centredLeft);
  pluginInfo.setText("No plugin loaded",juce::dontSendNotification);routeLabel.setText("Plugin route",juce::dontSendNotification);trackLabel.setText("Instrument track",juce::dontSendNotification);recordLabel.setText("Recording source",juce::dontSendNotification);
  route.addItem("Master effect",1);route.addItem("Track instrument",2);route.setSelectedId(1);route.setEnabled(false);
  trackChoice.setEnabled(false);recordSource.addItem("Dry audio input",1);recordSource.addItem("Master output",2);recordSource.setSelectedId(1);
  play.setEnabled(false);stop.setEnabled(false);pluginUI.setEnabled(false);unload.setEnabled(false);endRecord.setEnabled(false);
  juce::addDefaultFormatsToManager(formats);midiBuffer.ensureSize(65536);diskThread.startThread();
  open.onClick=[this]{chooser=std::make_unique<juce::FileChooser>("Open ORION render session",juce::File(),"*.orion-render");auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe)return;auto file=f.getResult();if(!file.existsAsFile())return;try{std::ifstream in(file.getFullPathName().toStdString());auto s=orion::readSession(in);safe->install(std::move(s));safe->setInfo(file.getFileName()+" loaded");}catch(const std::exception& ex){safe->setInfo(juce::String(ex.what()));}});};
  play.onClick=[this]{const juce::ScopedLock l(lock);if(loaded){resetLocked();engine->start();midi.reset();transport=true;}};
  stop.onClick=[this]{const juce::ScopedLock l(lock);resetLocked();};
  settings.onClick=[this]{finishRecording();juce::DialogWindow::LaunchOptions o;o.content.setOwned(new juce::AudioDeviceSelectorComponent(deviceManager,0,2,2,2,false,false,true,false));o.content->setSize(550,420);o.dialogTitle="Audio input / output";o.dialogBackgroundColour=juce::Colour(0xff222b28);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();};
  loadPlugin.onClick=[this]{setInfo("Choose a trusted VST3 only; plugins run in-process. Save your project first.");chooser=std::make_unique<juce::FileChooser>("Select VST3 file or bundle",juce::File(),"*.vst3",false);auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::canSelectDirectories,[safe](const juce::FileChooser& f){if(safe&&f.getResult()!=juce::File())safe->installPlugin(f.getResult());});};
  pluginUI.onClick=[this]{if(!plugin)return;if(editorWindow){editorWindow->setVisible(true);editorWindow->toFront(true);return;}auto* ed=plugin->createEditorIfNeeded();if(ed)editorWindow=std::make_unique<PluginWindow>(plugin->getName(),ed);else setInfo("This plugin provides no custom editor.");};
  unload.onClick=[this]{removePlugin();};
  trackChoice.onChange=[this]{const juce::ScopedLock l(lock);chosenTrack=std::max(0,trackChoice.getSelectedId()-1);rebuildLocked();};
  record.onClick=[this]{chooser=std::make_unique<juce::FileChooser>("Save stereo 24-bit WAV",juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("ORION take.wav"),"*.wav");auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(safe&&f.getResult()!=juce::File())safe->beginRecording(f.getResult().withFileExtension("wav"));});};
  endRecord.onClick=[this]{finishRecording();};setAudioChannels(0,2);startTimerHz(5);
#if ORION_EMBEDDED
 setupComposer();setSize(1280,920);
#endif
 }
 ~Player() override {
#if ORION_EMBEDDED
 composer.reset();
#endif
 stopTimer();shutdownAudio();finishRecording();removePlugin();diskThread.stopThread(5000);}
 void install(orion::Session s){{const juce::ScopedLock l(lock);session=std::move(s);loaded=true;chosenTrack=std::min(chosenTrack,int(session.tracks.size())-1);rebuildLocked();}updateTracks();play.setEnabled(true);stop.setEnabled(true);}
 void prepareToPlay(int block,double sr) override {
  const juce::ScopedLock l(lock);if(writer)recordingFault=true;sampleRate=sr;maxBlock=std::max(1,block);scratch.setSize(2,maxBlock);
  auto* dev=deviceManager.getCurrentAudioDevice();inputChannels=dev?dev->getActiveInputChannels().countNumberOfSetBits():0;
  if(plugin){if(pluginReady)plugin->releaseResources();pluginReady=configurePlugin(*plugin,instrument);}rebuildLocked();
 }
 void releaseResources() override {const juce::ScopedLock l(lock);resetLocked();if(writer)recordingFault=true;if(plugin&&pluginReady){plugin->releaseResources();pluginReady=false;}}
 void getNextAudioBlock(const juce::AudioSourceChannelInfo& b) override {
  const juce::ScopedTryLock l(lock);
  if(!l.isLocked()){if(captureActive.load())recordingFault=true;b.clearActiveBufferRegion();return;}
  auto& buf=*b.buffer;int n=b.numSamples,offset=b.startSample;
  if(writer&&!recordMaster&&inputChannels>0&&buf.getNumChannels()>0){auto* a=buf.getReadPointer(0,offset);auto* c=inputChannels>1&&buf.getNumChannels()>1?buf.getReadPointer(1,offset):a;capture(a,c,n);}
  b.clearActiveBufferRegion();if(buf.getNumChannels()<2||n>maxBlock)return;
  float* left=buf.getWritePointer(0,offset);float* right=buf.getWritePointer(1,offset);
  if(loaded&&transport){engine->process(left,right,n);if(!engine->playing()&&(!instrument||midi.done()))transport=false;}
  if(plugin&&pluginReady){
   midiBuffer.clear();float* pointers[2]={scratch.getWritePointer(0),scratch.getWritePointer(1)};juce::AudioBuffer<float> work(pointers,2,n);work.clear();
   if(instrument){if(transport)midi.block(n,[&](const orion::MidiEvent& e,int sample){const uint8_t bytes[3]={e.status,e.data1,e.data2};midiBuffer.addEvent(bytes,3,sample);});}
   else{work.copyFrom(0,0,left,n);work.copyFrom(1,0,right,n);}
   plugin->processBlock(work,midiBuffer);
   for(int i=0;i<n;i++){float a=work.getSample(0,i),c=work.getSample(1,i);if(!std::isfinite(a))a=0;if(!std::isfinite(c))c=0;left[i]=std::clamp(instrument?left[i]+a*session.master:a,-1.f,1.f);right[i]=std::clamp(instrument?right[i]+c*session.master:c,-1.f,1.f);}
  }
  if(writer&&recordMaster)capture(left,right,n);
 }
 void timerCallback() override {
  bool running=false,rec=false;double sr=48000;{const juce::ScopedTryLock l(lock);if(l.isLocked()){running=transport;rec=bool(writer);sr=sampleRate;}}
  play.setButtonText(running?"Playing":"Play");if(rec&&recordingFault.load()){finishRecording();return;}recordInfo.setText(rec?"Recording · "+juce::String(double(recordedFrames.load())/sr,1)+" s":"Recorder idle · 24-bit stereo WAV",juce::dontSendNotification);
 }
 void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(0xff181e1c));}
 void resized() override {auto r=getLocalBounds().reduced(18);
#if ORION_EMBEDDED
 if(composer){composer->setBounds(r.removeFromTop(std::max(250,r.getHeight()-385)));r.removeFromTop(8);}
#endif
title.setBounds(r.removeFromTop(42));info.setBounds(r.removeFromTop(54));auto row=r.removeFromTop(42);open.setBounds(row.removeFromLeft(180).reduced(3));play.setBounds(row.removeFromLeft(100).reduced(3));stop.setBounds(row.removeFromLeft(100).reduced(3));settings.setBounds(row.removeFromLeft(150).reduced(3));r.removeFromTop(12);row=r.removeFromTop(42);loadPlugin.setBounds(row.removeFromLeft(150).reduced(3));pluginUI.setBounds(row.removeFromLeft(150).reduced(3));unload.setBounds(row.removeFromLeft(150).reduced(3));pluginInfo.setBounds(r.removeFromTop(30));row=r.removeFromTop(40);routeLabel.setBounds(row.removeFromLeft(100));route.setBounds(row.removeFromLeft(155).reduced(3));trackLabel.setBounds(row.removeFromLeft(120));trackChoice.setBounds(row.removeFromLeft(145).reduced(3));r.removeFromTop(12);row=r.removeFromTop(42);recordLabel.setBounds(row.removeFromLeft(120));recordSource.setBounds(row.removeFromLeft(160).reduced(3));record.setBounds(row.removeFromLeft(140).reduced(3));endRecord.setBounds(row.removeFromLeft(150).reduced(3));recordInfo.setBounds(r.removeFromTop(30));}
};
class App final:public juce::JUCEApplication {
 struct Window:juce::DocumentWindow {Window():DocumentWindow("ORION Native Preview",juce::Colour(0xff181e1c),allButtons){setUsingNativeTitleBar(true);setContentOwned(new Player(),true);setResizable(true,true);centreWithSize(getWidth(),getHeight());setVisible(true);}void closeButtonPressed()override{juce::JUCEApplication::getInstance()->systemRequestedQuit();}};
 std::unique_ptr<Window> window;
 public:const juce::String getApplicationName()override{return "ORION Native Preview";}const juce::String getApplicationVersion()override{return "0.7.0";}void initialise(const juce::String&)override{window=std::make_unique<Window>();}void shutdown()override{window.reset();}
};
START_JUCE_APPLICATION(App)
