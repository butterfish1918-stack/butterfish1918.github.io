#include "engine.hpp"
#include "midi_timeline.hpp"
#include "mixer.hpp"
#include "rack.hpp"
#include "latency.hpp"
#include "package.hpp"
#include "project_folder.hpp"
#include "archive_original.hpp"
#include "archive_vinyl.hpp"
#include "recovery.hpp"
#include "recording_recovery.hpp"
#include "print.hpp"
#include "output_routes.hpp"
#include "sidechain.hpp"
#include "mastering.hpp"
#include "groups.hpp"
#include "bleed.hpp"
#include "room.hpp"
#include "tape.hpp"
#include "audio_health.hpp"
#include "performance_profile.hpp"
#include "release_update.hpp"
#include "release_update_io.hpp"
#include "read_ahead.hpp"
#include "effect_audition.hpp"
#include "plugin_library.hpp"
#include "plugin_discovery.hpp"
#include "plugin_scan_process.hpp"
#include "chain_preset.hpp"
#include "workspace.hpp"
#include "usability_flow.hpp"
#include "studio_context.hpp"
#include "session_overview.hpp"
#include "audio_timeline_panel.hpp"
#include "passage.hpp"
#include "rehearsal.hpp"
#include "punch.hpp"
#include "take_comp_panel.hpp"
#include "patchbay.hpp"
#include "modular_insert.hpp"
#include "batch_review.hpp"
#include "recording_snapshot.hpp"
#include "generation_equipment.hpp"
#include "production_comparison.hpp"
#include "studio_profile.hpp"
#include "era_desk.hpp"
#include "method_assistant.hpp"
#include "historical_equipment.hpp"
#include "recording_preflight.hpp"
#include "tape_bounce.hpp"
#include <filesystem>
#include <map>
#include <optional>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "archive_inspection_panel.hpp"
#include "archive_restoration_panel.hpp"
#include "archive_editions_panel.hpp"
#include "archive_album_panel.hpp"
#include "archive_assembly_panel.hpp"
#include "device_watch.hpp"
#include "device_profile.hpp"
#include "record_input.hpp"
#include "input_meter.hpp"
#include "take_destination.hpp"
#include "project_save_target.hpp"
#include "recent_projects.hpp"
#include "session_change.hpp"
#include "recall_policy.hpp"
#include "hardware_preflight.hpp"
#include "hardware_alignment.hpp"
#include "plugin_crash_journal.hpp"
#include "archive_cd_panel.hpp"
#include <fstream>
#include <memory>
#include <atomic>
#include <functional>
#include <sstream>
#include <cstring>
#if ORION_EMBEDDED
#include <juce_gui_extra/juce_gui_extra.h>
#include <BinaryData.h>
#endif

static std::optional<orion::VerifiedInstaller> installerAfterShutdown;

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
class ClipPanel final:public juce::Component {
 juce::ComboBox selection,track;juce::TextEditor step,offset,length,fadeIn,fadeOut,gain;juce::Label detail,message;
 juce::TextButton apply{"Apply edits"},remove{"Remove clip"};
 std::vector<orion::ClipSpec> specs;std::function<std::vector<orion::ClipSpec>(int,const orion::ClipSpec*,bool)> edit;
 void refresh(int index){selection.clear(juce::dontSendNotification);for(size_t i=0;i<specs.size();i++){auto& c=specs[i];selection.addItem(juce::String(int(i+1))+(c.take?(c.active?" · Active take · ":" · Archived take · "):" · ")+juce::File(juce::String::fromUTF8(c.path.c_str())).getFileName(),int(i+1));}if(!specs.empty())selection.setSelectedId(std::clamp(index+1,1,int(specs.size())),juce::dontSendNotification);showSelected();}
 void showSelected(){int i=selection.getSelectedId()-1;bool valid=i>=0&&i<int(specs.size());apply.setEnabled(valid);remove.setEnabled(valid);if(!valid){detail.setText("No audio clips. Import a WAV in the main window.",juce::dontSendNotification);return;}auto& c=specs[size_t(i)];track.setSelectedId(c.track+1,juce::dontSendNotification);step.setText(juce::String(c.step));offset.setText(juce::String(c.offset,12));length.setText(juce::String(c.length,12));fadeIn.setText(juce::String(c.fadeIn,12));fadeOut.setText(juce::String(c.fadeOut,12));gain.setText(juce::String(c.gain,4));detail.setText(juce::String::fromUTF8(c.path.c_str()),juce::dontSendNotification);}
 static double number(const juce::TextEditor& e){std::istringstream in(e.getText().toStdString());in.imbue(std::locale::classic());double v;std::string extra;if(!(in>>v)||(in>>extra)||!std::isfinite(v))throw std::runtime_error("Enter finite numeric values.");return v;}
 public:
 ClipPanel(std::vector<orion::ClipSpec> clips,int tracks,std::function<std::vector<orion::ClipSpec>(int,const orion::ClipSpec*,bool)> callback):specs(std::move(clips)),edit(std::move(callback)){
  setSize(650,390);addAndMakeVisible(selection);addAndMakeVisible(track);addAndMakeVisible(detail);addAndMakeVisible(message);addAndMakeVisible(apply);addAndMakeVisible(remove);
  for(auto* e:{&step,&offset,&length,&fadeIn,&fadeOut,&gain})addAndMakeVisible(*e);
  for(int i=0;i<tracks;i++)track.addItem("Track "+juce::String(i+1),i+1);
  selection.onChange=[this]{showSelected();};
  apply.onClick=[this]{int i=selection.getSelectedId()-1;if(i<0||i>=int(specs.size()))return;try{auto c=specs[size_t(i)];double st=number(step);if(st<0||st>2048||std::floor(st)!=st)throw std::runtime_error("Step must be an integer from 0 to 2048.");c.track=track.getSelectedId()-1;c.step=int(st);c.offset=number(offset);c.length=number(length);c.fadeIn=number(fadeIn);c.fadeOut=number(fadeOut);c.gain=float(number(gain));specs=edit(i,&c,false);refresh(i);message.setText("Clip updated. Original WAV unchanged.",juce::dontSendNotification);}catch(const std::exception& e){message.setText(juce::String(e.what()),juce::dontSendNotification);}};
  remove.onClick=[this]{int i=selection.getSelectedId()-1;if(i<0)return;try{specs=edit(i,nullptr,true);refresh(i);message.setText("Clip removed; source WAV retained.",juce::dontSendNotification);}catch(const std::exception& e){message.setText(juce::String(e.what()),juce::dontSendNotification);}};
  refresh(0);
 }
 void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff181e1c));g.setColour(juce::Colours::lightgrey);const char* names[]={"Mixer track","Start step (0-based)","Source offset (s)","Length (s)","Fade in (s)","Fade out (s)","Clip gain (0–2)"};for(int i=0;i<7;i++)g.drawText(names[i],18,80+i*32,190,28,juce::Justification::centredLeft);}
 void resized()override{auto r=getLocalBounds().reduced(18);selection.setBounds(r.removeFromTop(30));detail.setBounds(r.removeFromTop(32));juce::Component* fields[]={&track,&step,&offset,&length,&fadeIn,&fadeOut,&gain};for(int i=0;i<7;i++)fields[i]->setBounds(214,80+i*32,std::max(100,getWidth()-232),28);apply.setBounds(18,310,150,30);remove.setBounds(180,310,150,30);message.setBounds(18,344,getWidth()-36,30);}
};
// Background decoder; the audio callback only reads the SPSC cache.
class WaveReadAhead final:private juce::TimeSliceClient {
 juce::TimeSliceThread& thread;std::unique_ptr<juce::AudioFormatReader> reader;juce::AudioBuffer<float> scratch{2,8192};uint64_t next,limit;bool registered=false;
 int useTimeSlice()override{if(failed.load()||next>=limit)return 100;fill();return cache.free()>=8192?0:4;}
 void fill()noexcept{try{auto count=int(std::min<uint64_t>({uint64_t(cache.free()),8192,limit-next}));if(count<=0)return;if(!reader->read(&scratch,0,count,juce::int64(next),true,true)){failed=true;return;}auto* l=scratch.getReadPointer(0);auto* r=reader->numChannels==1?l:scratch.getReadPointer(1);next+=cache.write(l,r,size_t(count));}catch(...){failed=true;}}
 public:
 orion::StereoReadAhead cache;std::atomic<bool> failed{false};
 WaveReadAhead(juce::TimeSliceThread& t,std::unique_ptr<juce::AudioFormatReader> r,const orion::ClipSpec& spec):thread(t),reader(std::move(r)),next(uint64_t(spec.offset*reader->sampleRate)),limit(std::min<uint64_t>(uint64_t(reader->lengthInSamples),uint64_t(std::ceil((spec.offset+spec.length)*reader->sampleRate))+2)),cache(131072,next){
  while(next<limit&&cache.free()>=1&&!failed.load())fill();if(failed.load())throw std::runtime_error("Initial WAV read-ahead failed");thread.addTimeSliceClient(this);registered=true;
 }
 ~WaveReadAhead()override{if(registered)thread.removeTimeSliceClient(this);}
};
// Background write client. Only the producer in the audio callback pushes samples.
class WaveWriteAhead final:private juce::TimeSliceClient {
 juce::TimeSliceThread& thread;juce::File partial;std::unique_ptr<juce::AudioFormatWriter> writer;juce::AudioBuffer<float> scratch{2,8192};orion::StereoReadAhead queue{orion::printBufferFrames,0};uint64_t next=0;bool registered=false;
 int useTimeSlice()override{if(failed.load())return 100;drainBlock();return queue.end()>next?0:4;}
 void drainBlock()noexcept{try{
  auto n=int(std::min<uint64_t>(8192,queue.end()-next));if(n<=0)return;auto* l=scratch.getWritePointer(0);auto* r=scratch.getWritePointer(1);
  if(!queue.readBlock(next,l,r,size_t(n))){failed=true;return;}
  if(!writer->writeFromAudioSampleBuffer(scratch,0,n)){failed=true;return;}
  next+=uint64_t(n);queue.consumeBefore(next);
 }catch(...){failed=true;}}
 void detach(){if(registered){thread.removeTimeSliceClient(this);registered=false;}}
 public:
 std::atomic<bool> failed{false};
 WaveWriteAhead(juce::TimeSliceThread& t,const juce::File& destination,const juce::File& staging,double rate):thread(t),partial(staging){
  if(destination.exists()||partial.exists())throw std::runtime_error("WAV already exists");
  std::unique_ptr<juce::OutputStream> stream=partial.createOutputStream();if(!stream)throw std::runtime_error("Cannot create temporary WAV");
  juce::WavAudioFormat format;writer=format.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));if(!writer)throw std::runtime_error("Cannot create streamed WAV writer");
  thread.addTimeSliceClient(this);registered=true;
 }
 ~WaveWriteAhead()override{detach();while(writer&&!failed.load()&&next<queue.end())drainBlock();writer.reset();}
 bool push(const float* l,const float* r,size_t n)noexcept{if(failed.load()||queue.free()<n){failed=true;return false;}return queue.write(l,r,n)==n;}
 void finalize(uint64_t expected,double rate){
  detach();while(!failed.load()&&next<queue.end())drainBlock();
  if(failed.load()||next!=expected)throw std::runtime_error("Incomplete or failed streamed WAV");
  writer.reset();
  auto stream=partial.createInputStream();if(!stream)throw std::runtime_error("Cannot verify temporary WAV");
  juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(stream.release(),true));
  if(!reader||reader->numChannels!=2||reader->sampleRate!=rate||uint64_t(reader->lengthInSamples)!=expected||uint64_t(partial.getSize())<expected*6)throw std::runtime_error("Streamed WAV verification failed");
 }
 void promote(const juce::File& destination){if(destination.exists()||!partial.moveFileTo(destination))throw std::runtime_error("Cannot finalize take WAV");}
};
#if ORION_TEST_PROFILE
#define ORION_PROFILE_NAME "ORION Studio RC7 Test"
#define ORION_LOCK_SUFFIX "-rc7-test"
#define ORION_WINDOW_NAME "ORION Studio RC7 Test "
#else
#define ORION_PROFILE_NAME "ORION Studio"
#define ORION_LOCK_SUFFIX ""
#define ORION_WINDOW_NAME "ORION Studio "
#endif
static juce::File studioProfileDirectory(){return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile(ORION_PROFILE_NAME);}
class Player final : public juce::Component, public juce::AudioSource, private juce::Timer, private juce::MidiInputCallback {
 juce::AudioDeviceManager deviceManager;juce::AudioSourcePlayer audioSourcePlayer;
 std::unique_ptr<juce::XmlElement> approvedDevice;std::atomic<bool> routeApproved{false},deviceGraphFault{false},rackRestoreIncomplete{false};
 juce::String routeNotice="Audio device not yet approved";
 juce::TextButton open{"Open session"},play{"Play"},stop{"Stop"},settings{"Audio device"},loadPlugin{"Plugin library"},pluginUI{"Plugin editor"},unload{"Unload plugin"},record{"Record WAV"},recordAs{"Record as..."},inputDesk{"Input meters"},endRecord{"Stop recording"},saveRackButton{"Save rack"},openRackButton{"Open trusted rack"},paramSet{"Apply curve"},paramClear{"Clear curve"},importAudio{"Import WAV"},editAudio{"Audio clips"},printTake{"Commit to WAV"},toggleTake{"Source / take"},layerEdit{"Layer settings"},outputEdit{"Mic outputs"},performerEdit{"Performer"},sidechainEdit{"Sidechain"},masterEdit{"Control room"},groupEdit{"Group buses"},multiPrint{"Recording desk"},bleedEdit{"Bleed"},roomEdit{"Live room"},tapeEdit{"Tape machine"},micEdit{"Mic locker"},soundEdit{"Soundcheck"},takeEdit{"Takes / comp"},sessionEdit{"Session / studio"},hardwareEdit{"Hardware MIDI"},healthEdit{"Diagnostics"},salvageEdit{"Recover WAVs"},assetEdit{"Audio assets"},mixEdit{"Mix history"},pluginCompare{"Plugin A/B"},effectCompare{"Effect audition"},safeRackButton{"Safe rack"},pluginInventory{"Plugin inventory"},chainPreset{"Chain presets"},timelineEdit{"Audio timeline"},clickEdit{"Monitor click"},rehearse{"Rehearse / count-in"},punchEdit{"Punch passage"},compEdit{"Graphical comp"},patchEdit{"Studio patchbay"},insertEdit{"Insert chain"},transferEdit{"Copy / move insert"},batchReampEdit{"Reamp take batch"},batchReviewEdit{"Compare takes"},snapshotEdit{"Recording setups"},profileEdit{"Studio workflow"},eraDeskEdit{"Era desk"},methodEdit{"Production method"},historicalEdit{"Era equipment"};
#if ORION_EMBEDDED
 std::unique_ptr<ComposerView> composer;
 std::unique_ptr<orion::ProjectPackage> pendingPackage;juce::File pendingRecordingDirectory,pendingSaveRoot,pendingOpenedFile,selectedProjectToOpen,selectedCheckpoint;juce::Time selectedCheckpointTime;juce::int64 selectedCheckpointSize=0;bool selectedProjectSafe=false;juce::String pendingToken,pendingApplyToken;double pendingOpenAt=0,pendingApplyAt=0;bool pendingSafeOpen=false,pendingRelinked=false,recallIncomplete=false;juce::File pendingRecentFile;std::string pendingBaselineComposition;uint64_t pendingStructural=0,pendingFull=0;bool pendingBaselineValid=false;double lastRecoveryAttempt=-300000,lastDraftAttempt=-60000;uint64_t lastDraftSignature=0;bool draftSignatureKnown=false;uint64_t lastRecoverySignature=0;bool recoverySignatureKnown=false;juce::InterProcessLock checkpointLock{"ORION-Studio-recovery-v1" ORION_LOCK_SUFFIX},startupSessionLock{"ORION-Studio-active-session-v1" ORION_LOCK_SUFFIX};bool startupMarkerOwned=false,startupMarkerLockHeld=false,startupRecoveryPrompt=false;
 void bridgeStatus(const juce::String& message){if(composer)composer->emitEventIfBrowserIsVisible("orion-status",message);}
 void setupComposer(){
  using W=juce::WebBrowserComponent;
  auto opts=W::Options{}.withBackend(W::Options::Backend::webview2)
    .withNativeIntegrationEnabled()
#if ORION_TEST_PROFILE
    .withWinWebView2Options(W::Options::WinWebView2{}.withUserDataFolder(studioProfileDirectory().getChildFile("WebView2")))
#endif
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
        std::istringstream input(text.toStdString());auto s=orion::readSession(input);
        std::vector<std::string> ids,names;std::vector<orion::Automation> lanes;std::vector<bool> mutes;
        if(auto* list=obj->getProperty("trackInfo").getArray()){for(auto& x:*list){auto* tr=x.getDynamicObject();if(!tr)throw std::runtime_error("Invalid track metadata");auto id=tr->getProperty("id").toString().toStdString(),name=tr->getProperty("name").toString().toStdString();if(id.empty()||id.size()>100||name.size()>400||std::find(ids.begin(),ids.end(),id)!=ids.end())throw std::runtime_error("Invalid track identity");ids.push_back(id);names.push_back(name);orion::Automation lane;auto raw=tr->getProperty("automation");if(!raw.isVoid()){auto* arr=raw.getArray();if(!arr||arr->size()!=3)throw std::runtime_error("Invalid automation lanes");for(int k=0;k<3;k++){auto* points=arr->getReference(k).getArray();if(!points||points->size()>256)throw std::runtime_error("Invalid automation lane length");for(auto& point:*points){auto* p=point.getDynamicObject();if(!p)throw std::runtime_error("Invalid automation point");auto a=p->getProperty("step"),b=p->getProperty("value");double step=double(a),value=double(b);if(!(a.isInt()||a.isInt64()||a.isDouble())||!(b.isInt()||b.isInt64()||b.isDouble())||!std::isfinite(step)||step<0||step>s.bars*16||std::floor(step)!=step||!std::isfinite(value)||value<(k==1?-1:0)||value>1)throw std::runtime_error("Invalid automation point");lane[k].push_back({int(step),float(value)});}}}orion::validateAutomation(lane,s.bars*16);lanes.push_back(std::move(lane));mutes.push_back(bool(tr->getProperty("muted")));}if(ids.size()!=s.tracks.size())throw std::runtime_error("Track metadata does not match session");}
        install(std::move(s),std::move(ids),std::move(names),std::move(lanes),std::move(mutes));
        bool start=bool(obj->getProperty("play"));
        if(start){const juce::ScopedLock l(lock);if(!startLocked()){bridgeStatus("Native playback could not start; inspect desktop status.");return;}}
        bridgeStatus(start?"Native playback started.":"Native arrangement received.");
      }catch(const std::exception& e){bridgeStatus("Native session rejected: "+juce::String(e.what()));}
    })
    .withEventListener("orion-save-package",[this](juce::var payload){try{if(saveHold()){bridgeStatus("Full save already pending");return;}requestPackageSave(payload);}catch(const std::exception& e){cancelTransition("Project save failed: "+juce::String(e.what()));bridgeStatus("Project save failed: "+juce::String(e.what()));}})
    .withEventListener("orion-save-folder",[this](juce::var payload){try{if(saveHold()){bridgeStatus("Full save already pending");return;}requestFolderSave(payload);}catch(const std::exception& e){cancelTransition("Project save failed: "+juce::String(e.what()));bridgeStatus("Project save failed: "+juce::String(e.what()));}})
    .withEventListener("orion-full-save-response",[this](juce::var payload){auto* o=payload.getDynamicObject();if(!o||saveRequestToken.isEmpty()||o->getProperty("token").toString()!=saveRequestToken)return;saveRequestToken.clear();if(!bool(o->getProperty("ok"))){cancelTransition("Full save cancelled or failed: "+o->getProperty("error").toString());return;}try{auto forceChoose=saveAsRequested;saveAsRequested=false;requestFolderSave(payload,forceChoose);}catch(const std::exception& e){cancelTransition("Project save failed: "+juce::String(e.what()));bridgeStatus("Project save failed: "+juce::String(e.what()));}})
    .withEventListener("orion-new-full-project",[this](juce::var payload){try{if(!updateIdle())throw std::runtime_error("Finish active work first");auto snap=packageSnapshot(payload);auto package=std::make_unique<orion::ProjectPackage>();package->composition=packageComposition(payload);package->rack.session=snap.first;package->rack.master=snap.first.master;auto* o=payload.getDynamicObject();auto meta=o->getProperty("trackInfo");auto* list=meta.getArray();if(!list||size_t(list->size())!=snap.second.size())throw std::runtime_error("Invalid new track metadata");for(size_t i=0;i<snap.second.size();++i){orion::RackChannel c;c.id=snap.second[i];auto* tr=list->getReference(int(i)).getDynamicObject();if(!tr)throw std::runtime_error("Invalid new track");c.name=tr->getProperty("name").toString().toStdString();c.gain=snap.first.tracks[i].volume;c.pan=snap.first.tracks[i].pan;c.placement=orion::defaultPlacement(int(i));package->rack.channels.push_back(std::move(c));}orion::validateRack(package->rack);pendingSafeOpen=true;sendProjectOpen(std::move(package));}catch(const std::exception& e){setInfo("New project failed: "+juce::String(e.what()));}})
    .withEventListener("orion-composition-change",[this](juce::var payload){auto* o=payload.getDynamicObject();if(o&&sessionChange.baseline&&o->getProperty("token").toString()==baselineToken)sessionChange.composition(bool(o->getProperty("changed")));})
    .withEventListener("orion-change-check-response",[this](juce::var payload){auto* o=payload.getDynamicObject();if(!o||changeCheckToken.isEmpty()||o->getProperty("token").toString()!=changeCheckToken)return;changeCheckToken.clear();try{if(!bool(o->getProperty("ok"))||!updateIdle()||saveHold()||scanActive)throw std::runtime_error("Session check unavailable");auto snap=packageSnapshot(payload);sessionChange.composition(orion::recoverySignature(packageComposition(payload),"")!=baselineCompositionSignature);auto rack=captureRack();orion::verifyCompositionSnapshot(rack,snap.first,snap.second);sessionChange.native(structuralSignature(rack));sessionChange.verify(fullSignature(rack));changeCheckedAt=juce::Time::getCurrentTime().formatted("%H:%M:%S");setInfo("Session comparison completed; see session status. Asset contents are not reverified.");}catch(const std::exception& e){sessionChange.checked=false;setInfo("Session comparison incomplete: "+juce::String(e.what()));}})
    .withEventListener("orion-recovery-save",[this](juce::var payload){bool manual=false;if(auto* o=payload.getDynamicObject())manual=bool(o->getProperty("manual"));try{saveRecovery(payload,manual);}catch(const std::exception& e){if(manual)bridgeStatus("Recovery save failed: "+juce::String(e.what()));else setInfo("Automatic recovery not saved: "+juce::String(e.what()));}})
    .withEventListener("orion-recovery-open",[this](juce::var){try{showRecoveryCheckpoints();}catch(const std::exception& e){bridgeStatus("Project open failed: "+juce::String(e.what()));}})
    .withEventListener("orion-open-safe",[this](juce::var){requestTransition(8);})
    .withEventListener("orion-open-package",[this](juce::var){requestTransition(4);})
    .withEventListener("orion-package-validated",[this](juce::var payload){try{completePackageOpen(payload);}catch(const std::exception& e){pendingPackage.reset();pendingToken.clear();setEnabled(true);bridgeStatus("Project open failed: "+juce::String(e.what()));}})
    .withEventListener("orion-package-applied",[this](juce::var payload){finishProjectAcknowledgement(payload);})
    .withEventListener("orion-play-current",[this](juce::var payload){try{auto snapshot=packageSnapshot(payload);const juce::ScopedLock l(lock);if(!loaded)throw std::runtime_error("No native session");if(orion::sessionText(snapshot.first)!=orion::sessionText(session)||snapshot.second!=trackIds)throw std::runtime_error("Native arrangement changed; use Send to native");bridgeStatus(startLocked()?"Native saved mix playing.":"Native playback could not start.");}catch(const std::exception& e){bridgeStatus(juce::String(e.what()));}})
    .withEventListener("orion-stop",[this](juce::var){const juce::ScopedLock l(lock);resetLocked();bridgeStatus("Native playback stopped.");});
  composer=std::make_unique<ComposerView>(opts);addAndMakeVisible(*composer);composer->goToURL(W::getResourceProviderRoot());
 }
#endif
 std::array<juce::TextButton,7> workspaceTabs;orion::Workspace workspace=orion::Workspace::Recording;orion::StudioProfile studioProfile;orion::TapeSheet tapeSheet;juce::ToggleButton expandComposer{"Expand composition"};juce::Label workspaceHint;juce::TextButton previousWorkspace{"Previous"},nextWorkspace{"Next"},studioNavigator{"Studio navigator"},contextTools{"Context tools"},sessionOverview{"Overview"},archiveDesk{"Archive & Restoration"},updateDesk{"Check updates"},newFull{"New project"},openFull{"Open project"},projectDesk{"Project browser"},recallReport{"Recall report"},checkSession{"Check changes"},saveFull{"Save session"},saveAsFull{"Save session as..."},chainDesk{"Track signal chain"};juce::Label studioState;juce::String lastFullSave="No confirmed full save";int transitionIntent=0;bool transitionPrompt=false,fullSaveInProgress=false,saveAsRequested=false;juce::File confirmedSaveRoot;orion::SessionChange sessionChange;uint64_t baselineCompositionSignature=0;juce::String baselineToken,changeCheckToken,changeCheckedAt;double changeCheckAt=0,nextStructuralCheck=0;juce::String saveRequestToken;double saveRequestAt=0;std::shared_ptr<orion::UpdateTransfer> updateTransfer;std::optional<orion::VerifiedInstaller> preparedUpdate;bool compositionExpanded=false;
 juce::ComboBox trackChoice,recordSource;juce::Label title,info,pluginInfo,recordInfo,routeLabel,trackLabel,recordLabel;
 std::unique_ptr<juce::FileChooser> chooser;
 orion::DiscoveryCache pluginDiscovery;bool scanActive=false;
 std::unique_ptr<orion::Engine> engine=std::make_unique<orion::Engine>();
 struct Slot {std::unique_ptr<juce::AudioPluginInstance> instance;juce::PluginDescription description;std::vector<orion::ParameterLane> automation;orion::PluginAB comparison;std::optional<orion::RackPlugin> deferred;juce::String deferReason;orion::EffectAudition audition;float wet=1.f;std::vector<float> baseline;std::array<orion::StereoDelay,8> outputAlign;std::array<int,8> busChannels{};orion::StereoDelay keyAlign;int keyChannels=0,plannedFxLatency=0;orion::InsertTiming plannedInsert;orion::BusTopology plannedBuses;bool ready=false;};
 struct Channel {orion::ChannelMix mix;orion::Automation automation;Slot synth;std::array<Slot,3> extraSynth;std::array<orion::LayerSettings,4> layers{};std::array<orion::OutputRoutes,4> outputs{orion::defaultOutputs(),orion::defaultOutputs(),orion::defaultOutputs(),orion::defaultOutputs()};orion::Performer performer;std::array<orion::Sidechain,2> sidechains{};int group=-1;orion::BleedRow bleed{};std::array<orion::BleedPath,16> bleedPaths;orion::RoomPlacement placement;orion::MicSettings microphones;orion::MicStrip micStrip;orion::SoundcheckSettings calibration;orion::SoundcheckStrip soundcheck;int midiChannel=0;std::array<std::array<orion::BleedPath,orion::roomPathCount>,16> roomPaths;orion::StereoDelay preMixAlign,tapeAlign;orion::TapeTrack tapeTrack;std::array<Slot,2> fx;std::array<Slot,4> rec;bool committed=false;std::array<orion::MidiTimeline,4> midi;orion::StereoDelay inputAlign;std::array<int,4> plannedLayerLatency{};orion::StereoDelay align,clipAlign;};
 std::vector<orion::AudioClip> audioClips;uint64_t clipRevision=0;juce::TimeSliceThread readThread{"ORION WAV read-ahead"};std::vector<std::unique_ptr<WaveReadAhead>> readAhead;std::vector<std::unique_ptr<WaveReadAhead>> reviewReaders;float reviewGain=1.f;uint64_t reviewFrame=0,reviewFirst=0,reviewEnd=0;bool reviewPlaying=false,reviewFailed=false;uint64_t archiveReviewToken=0,archiveReviewSerial=0;std::atomic<uint64_t> diskUnderruns{0};bool diskFault=false;
 struct PrintTrack:orion::StreamPrintProgress {int track=0;juce::File file,dryFile,wetPartial,dryPartial;std::unique_ptr<WaveWriteAhead> wet,dry;orion::StreamPrintProgress dryProgress;};
 struct PunchRequest {size_t base=0;orion::PunchRange range;};
 struct PrintJob {std::vector<PrintTrack> takes;bool ready=false,failed=false,ownsFolder=false,review=false;double rate=48000;juce::File folder,journalFile;std::string origin;std::optional<PunchRequest> punch;int reampTrack=-1;std::shared_ptr<const orion::AudioData> reampData;std::array<std::unique_ptr<WaveReadAhead>,16> reampReaders;std::array<std::string,16> reampPaths;uint64_t reampFrames=0;bool batchReamp=false;bool reamping(int t)const noexcept{return reampTrack==t||bool(reampReaders[t]);}~PrintJob(){takes.clear();if(ownsFolder&&!journalFile.existsAsFile())folder.deleteFile();}};
 orion::RecordingDeskSettings deskSettings;bool deskInitialized=false;std::unique_ptr<PrintJob> printing;std::atomic<bool> printActive{false},printDropout{false};
 std::array<Channel,16> channels;std::array<Slot,2> masterFx;struct Group {orion::GroupSettings settings;std::array<Slot,2> fx;orion::StereoDelay align;};std::array<Group,4> groups;orion::GroupTiming groupTiming;orion::StereoDelay directAlign;std::unique_ptr<orion::SendDelay> sendDelay=std::make_unique<orion::SendDelay>();
 juce::AudioBuffer<float> stems,sendBus,clipBus,layerBus,keyBus,effectBus,groupBus,premasterBus,bleedSources,bleedScratch,auditionScratch;orion::MixTiming mixTiming;orion::LatencyPlan latencyPlan;bool latencyFault=false,latencyNotice=false;juce::Slider fader,panFader,sendFader,masterFader;juce::ToggleButton muteButton{"Mute"},soloButton{"Solo"};juce::ComboBox slotChoice,paramChoice;juce::TextEditor paramPoints;juce::Label mixerInfo,paramHint;uint32_t ensembleSeed=1977;float masterGain=.7f,masterPeak=0,monitorGain=.7f;orion::MasterSettings mastering;orion::RoomSettings room;orion::TapeSettings tape;orion::SessionLog sessionLog;orion::MixHistory mixHistory;std::vector<orion::NamedMix> namedMixes;bool mixDragging=false;uint64_t pluginRevision=0;std::array<int,16> tapeRawLatency{};int tapeBoundary=0;std::vector<double> tapeCurve;orion::StereoMeter preMeter,postMeter;bool monitorMono=false,monitorDim=false,monitorMute=false,overload=false;bool loadingPlugin=false;
 orion::Session session;std::vector<std::string> trackIds,trackNames;bool loaded=false;double sampleRate=48000;int maxBlock=512;
 juce::CriticalSection lock;orion::AudioHealth health;orion::StageProfiler stageProfiler;orion::ClipTrackIndex clipTrackIndex;uint64_t indexedClipRevision=0;bool clipIndexValid=false;orion::DeviceWatch deviceWatch;std::atomic<double> healthRate{48000};std::atomic<bool> hardwareRunning{false},syncLost{false};bool renderFault=false,renderNotice=false,syncNotice=false;
 juce::AudioPluginFormatManager formats;std::unique_ptr<PluginWindow> editorWindow;orion::PluginLibrary library;juce::InterProcessLock libraryLock{"ORION-Studio-plugin-library-v1" ORION_LOCK_SUFFIX};bool libraryWritable=false,libraryLockHeld=false,pluginRecoveryPending=false;orion::PluginCrashJournal sessionPlugins,previousPlugins;juce::String recoveryJournalError,libraryError;
 juce::MidiBuffer midiBuffer,liveMidi;juce::MidiMessageCollector midiInputQueue;std::unique_ptr<juce::MidiInput> externalIn;std::unique_ptr<juce::MidiOutput> externalOut;juce::String inputPort,outputPort;bool midiInputPresent=false,midiOutputPresent=false;uint64_t nextMidiPresenceCheck=0;orion::HardwareSettings hardware;std::atomic<int> incomingTransport{0},incomingCC{-1};std::atomic<uint64_t> lastClockUs{0},clockPeriodUs{0},midiMessageCount{0};std::atomic<unsigned> clockPulseCount{0};bool externalStarted=false;std::array<bool,17> outputActive{};bool scheduledClock=false;bool transport=false;uint64_t automationFrame=0;orion::PassageGate passage;orion::ClickSettings clickSettings;orion::CountIn countIn;bool rehearsal=false;std::vector<orion::RehearsalMarker> markers;uint64_t markerRevision=0;int chosenTrack=0;
 juce::TimeSliceThread diskThread{"ORION WAV writer"};
 std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;int recordTap=0,recordChannelCount=2,recordPackedInput=0;double recordingWriterRate=0;int inputChannels=0;std::array<int,2> physicalInputs{{-1,-1}};juce::String recordRouteSignature;uint64_t recordRouteRevision=0,lastRecordDeviceGeneration=0;std::atomic<uint64_t> recordDeviceGeneration{0};bool recordingChooserPending=false,recordingRecoveryNoticeShown=false;std::array<orion::InputMeter,2> rawInputMeters;std::array<orion::InputReading,2> rawMeterDisplay{};std::array<int,2> rawMeterPhysical{{-1,-1}};uint64_t rawMeterDisplayAt=0;bool rawMeterResetPending=false;std::atomic<bool> recordingFault{false},captureActive{false};std::atomic<uint64_t> recordedFrames{0};juce::File recordingFile,projectRecordingDirectory,recoverySourceFile,directRecordingJournal;std::unique_ptr<juce::InterProcessLock> directRecordingLock;uint64_t recordingProjectRevision=0;
 bool vinylActive=false,vinylPending=false,vinylFailed=false,vinylDeskOpen=false;juce::File vinylFile,vinylRoot;std::string vinylTitle,vinylDevice;uint32_t vinylSampleRate=0;uint64_t vinylLimit=0,vinylFinalFrames=0;std::vector<uint64_t> vinylMarkers;std::atomic<float> vinylPeakL{0},vinylPeakR{0};std::atomic<uint64_t> vinylClipped{0};
 bool saveHold()const noexcept{return orion::sessionSaveHold(fullSaveInProgress,saveRequestToken.isNotEmpty(),transitionIntent!=0);}
 void releaseSaveControls(){incomingTransport.exchange(0);incomingCC.exchange(-1);}
 void cancelTransition(const juce::String& reason){if(saveHold())sessionChange.failed=true;if(saveHold())releaseSaveControls();transitionIntent=0;saveRequestToken.clear();saveAsRequested=false;fullSaveInProgress=false;setEnabled(true);setInfo(reason);}
 void setInfo(juce::String s){info.setText(s,juce::dontSendNotification);}
 void eachSlot(const std::function<void(Slot&,bool)>& fn){for(auto& c:channels){fn(c.synth,true);for(auto& x:c.extraSynth)fn(x,true);for(auto& x:c.rec)fn(x,false);for(auto& x:c.fx)fn(x,false);}for(auto& g:groups)for(auto& x:g.fx)fn(x,false);for(auto& x:masterFx)fn(x,false);}
 Slot* selectedSlot(){int id=slotChoice.getSelectedId();if(id>=20&&id<28)return &groups[size_t((id-20)/2)].fx[size_t((id-20)%2)];if(id>=4&&id<=5)return &masterFx[size_t(id-4)];if(!loaded||chosenTrack<0||chosenTrack>=int(session.tracks.size()))return nullptr;if(id==1)return &channels[chosenTrack].synth;if(id>=10&&id<=12)return &channels[chosenTrack].extraSynth[size_t(id-10)];if(id==2||id==3)return &channels[chosenTrack].fx[size_t(id-2)];if(id>=6&&id<=9)return &channels[chosenTrack].rec[size_t(id-6)];return nullptr;}
 static std::string parameterId(juce::AudioProcessorParameter* p){if(auto* identified=dynamic_cast<juce::AudioProcessorParameterWithID*>(p))return identified->paramID.toStdString();return {};}
 static bool parameterMatches(juce::AudioPluginInstance& instance,const orion::ParameterLane& lane){const auto& params=instance.getParameters();if(lane.index<0||lane.index>=params.size())return false;auto* p=params[lane.index];return p&&p->isAutomatable()&&p->getName(256).toStdString()==lane.name&&parameterId(p)==lane.id;}
 void refreshParameterCurve(){
  auto* sl=selectedSlot();int index=paramChoice.getSelectedId()-1;paramPoints.clear();
  if(!sl||!sl->instance||index<0||index>=sl->instance->getParameters().size()){paramSet.setEnabled(false);paramClear.setEnabled(false);paramHint.setText("Select a loaded plugin parameter.",juce::dontSendNotification);return;}
  auto* p=sl->instance->getParameters()[index];auto lane=std::find_if(sl->automation.begin(),sl->automation.end(),[&](auto& a){return a.index==index;});
  juce::String text;if(lane!=sl->automation.end())for(auto& pt:lane->points)text+=juce::String(pt.step)+" "+juce::String(pt.value,5)+"\n";
  paramPoints.setText(text,false);paramSet.setEnabled(loaded&&!loadingPlugin);paramClear.setEnabled(lane!=sl->automation.end()&&!loadingPlugin);
  paramHint.setText("Normalized 0–1 · step 0–"+juce::String(loaded?session.bars*16:0)+" · one step/value pair per line · current "+juce::String(p->getValue(),3),juce::dontSendNotification);
 }
 void refreshParameters(){paramChoice.clear(juce::dontSendNotification);auto* sl=selectedSlot();if(sl&&sl->instance){const auto& params=sl->instance->getParameters();for(int i=0;i<params.size()&&i<65536;i++){auto* p=params[i];if(p&&p->isAutomatable())paramChoice.addItem(juce::String(i+1)+" · "+p->getName(256),i+1);}if(paramChoice.getNumItems())paramChoice.setSelectedItemIndex(0,juce::dontSendNotification);}refreshParameterCurve();}
 void editParameterCurve(bool clear){
  auto* sl=selectedSlot();int index=paramChoice.getSelectedId()-1;if(!loaded||loadingPlugin||captureActive.load()||printing||!sl||!sl->instance||index<0||index>=sl->instance->getParameters().size()){setInfo("Select an automatable parameter and stop recording first.");return;}
  try{const juce::ScopedLock l(lock);auto* p=sl->instance->getParameters()[index];if(!p||!p->isAutomatable())throw std::runtime_error("Parameter unavailable");
   auto next=sl->automation;next.erase(std::remove_if(next.begin(),next.end(),[&](auto& a){return a.index==index;}),next.end());
   if(!clear){orion::ParameterLane lane;lane.index=index;lane.name=p->getName(256).toStdString();lane.id=parameterId(p);
    std::istringstream input(paramPoints.getText().toStdString());input.imbue(std::locale::classic());std::string line;while(std::getline(input,line)){std::istringstream row(line);row.imbue(std::locale::classic());row>>std::ws;if(row.eof())continue;orion::AutomationPoint pt;std::string extra;if(!(row>>pt.step>>pt.value)||(row>>extra))throw std::runtime_error("Enter one integer step and normalized value per line");lane.points.push_back(pt);if(lane.points.size()>256)throw std::runtime_error("Maximum 256 points per parameter");}
    if(lane.points.empty())throw std::runtime_error("Enter points or use Clear curve");
    std::sort(lane.points.begin(),lane.points.end(),[](auto& a,auto& b){return a.step<b.step;});next.push_back(std::move(lane));}
   orion::validateParameterLanes(next,session.bars*16);resetLocked();sl->automation=std::move(next);sl->baseline.clear();setInfo(clear?"Plugin automation cleared.":"Plugin automation saved; play to audition.");
  }catch(const std::exception& e){setInfo(juce::String(e.what()));return;}refreshParameterCurve();
 }
 void restoreBaselines(Slot& sl){if(sl.instance&&sl.baseline.size()==sl.automation.size()){auto& params=sl.instance->getParameters();for(size_t i=0;i<sl.automation.size();i++){int idx=sl.automation[i].index;if(idx>=0&&idx<params.size())params[idx]->setValue(sl.baseline[i]);}}sl.baseline.clear();}
 void captureBaselines(Slot& sl){sl.baseline.clear();if(!sl.instance)return;for(auto& lane:sl.automation){if(!parameterMatches(*sl.instance,lane)){sl.baseline.clear();return;}sl.baseline.push_back(sl.instance->getParameters()[lane.index]->getValue());}}
 orion::MixState currentMix()const{
  orion::MixState state;state.master=masterGain;state.mastering=mastering;for(int g=0;g<4;g++)state.groups[g]=groups[g].settings;
  for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];state.channels.push_back({c.mix.gain,c.mix.pan,c.mix.send,c.mix.mute,c.mix.solo,c.group});}return state;
 }
 bool recallBlocked()const noexcept{
 if(rackRestoreIncomplete.load())return true;
#if ORION_EMBEDDED
 return bool(pendingPackage)||pendingApplyToken.isNotEmpty()||recallIncomplete;
#else
 return false;
#endif
 }
 bool mixEditable()const{return loaded&&!printing&&!captureActive.load()&&!loadingPlugin&&!scanActive&&!recallBlocked();}
 void recordMixEdit(){if(mixEditable())mixHistory.record(currentMix());}
 void applyMix(const orion::MixState& state){
  orion::validateMix(state,session.tracks.size());resetLocked();masterGain=state.master;mastering=state.mastering;
  for(int g=0;g<4;g++)groups[g].settings=state.groups[g];for(size_t i=0;i<state.channels.size();i++){auto& c=channels[i];auto& m=state.channels[i];c.mix.gain=m.gain;c.mix.pan=m.pan;c.mix.send=m.send;c.mix.mute=m.mute;c.mix.solo=m.solo;c.group=m.group;}refreshMixer();
 }
 static juce::File deviceProfileFile(){return studioProfileDirectory().getChildFile("Audio device v1.xml");}
 std::unique_ptr<juce::XmlElement> activeDeviceProfile(){
  auto* dev=deviceManager.getCurrentAudioDevice();if(!dev||!dev->isOpen())return {};
  auto s=deviceManager.getAudioDeviceSetup();auto x=std::make_unique<juce::XmlElement>("DEVICESETUP");
  x->setAttribute("orionProfileVersion",1);x->setAttribute("deviceType",dev->getTypeName());x->setAttribute("audioInputDeviceName",s.inputDeviceName);x->setAttribute("audioOutputDeviceName",s.outputDeviceName);
  x->setAttribute("audioDeviceRate",dev->getCurrentSampleRate());x->setAttribute("audioDeviceBufferSize",dev->getCurrentBufferSizeSamples());
  auto in=dev->getActiveInputChannels(),out=dev->getActiveOutputChannels();
  x->setAttribute("audioDeviceInChans",in.toString(2));x->setAttribute("audioDeviceOutChans",out.toString(2));
  auto names=[](const juce::StringArray& all,const juce::BigInteger& bits){juce::StringArray selected;for(int i=0;i<all.size();++i)if(bits[i])selected.add(juce::String(i)+":"+all[i]);return selected.joinIntoString("\n");};
  x->setAttribute("orionInputNames",names(dev->getInputChannelNames(),in));x->setAttribute("orionOutputNames",names(dev->getOutputChannelNames(),out));return x;
 }
 bool audioReady()const noexcept{return routeApproved.load()&&!deviceGraphFault.load()&&!rackRestoreIncomplete.load()&&deviceWatch.ready(orion::deviceMillis());}
 void refreshDeviceApproval(){
  auto current=activeDeviceProfile();bool match=approvedDevice&&current&&orion::sameDeviceProfile(*approvedDevice,*current);
  bool was=routeApproved.exchange(match);
  if(!match){routeNotice="Audio route unapproved — open Audio device and Use and remember";if(was){++recordDeviceGeneration;const juce::ScopedLock l(lock);stopForDeviceFaultLocked();setInfo(routeNotice);}}
  else if(deviceGraphFault.load())routeNotice="Audio graph preparation failed — inspect plugins and reopen audio device";
  else if(!deviceWatch.ready(orion::deviceMillis()))routeNotice="Audio device interrupted or awaiting callbacks";
  else routeNotice="Approved audio route";
 }
 void initializeAudioProfile(){
  try{approvedDevice=orion::readDeviceProfile(deviceProfileFile());if(approvedDevice){
   auto type=approvedDevice->getStringAttribute("deviceType");bool found=false;
   for(auto* available:deviceManager.getAvailableDeviceTypes())if(available->getTypeName()==type){found=true;break;}
   if(!found)throw std::runtime_error("Saved audio driver unavailable");
   auto error=deviceManager.initialise(0,2,approvedDevice.get(),false);if(error.isNotEmpty())throw std::runtime_error(error.toStdString());
   auto actual=activeDeviceProfile();if(!actual||!orion::sameDeviceProfile(*approvedDevice,*actual))throw std::runtime_error("Saved device or channel layout changed");
  }else{auto error=deviceManager.initialise(0,2,nullptr,false);if(error.isNotEmpty())throw std::runtime_error(error.toStdString());auto actual=activeDeviceProfile();if(actual&&actual->getStringAttribute("audioDeviceInChans")=="0"&&orion::validDeviceProfile(*actual))approvedDevice=std::move(actual);}
  }catch(const std::exception& e){deviceManager.closeAudioDevice();setInfo("Audio recall failed: "+juce::String(e.what())+". Open Audio device to select hardware.");}
  deviceManager.addAudioCallback(&audioSourcePlayer);audioSourcePlayer.setSource(this);refreshDeviceApproval();
 }
 void rememberActiveDevice(){
  if(captureActive.load()||printing||saveHold()||transport||countIn.active||reviewPlaying||scanActive||loadingPlugin||recordingChooserPending)throw std::runtime_error("Stop active work first");
  auto x=activeDeviceProfile();if(!x||!orion::validDeviceProfile(*x))throw std::runtime_error("Open a valid device with two outputs and at most two inputs first");
  juce::InterProcessLock fileLock("ORION-audio-device-profile-v1");if(!fileLock.enter(0))throw std::runtime_error("Another ORION instance is saving audio settings");
  orion::writeDeviceProfile(deviceProfileFile(),*x);approvedDevice=std::move(x);refreshDeviceApproval();setInfo("Audio device approved and remembered locally.");
 }
 void showAudioDeviceSettings(){
  if(printing||captureActive.load()||saveHold()||scanActive||loadingPlugin||recordingChooserPending||vinylDeskOpen||vinylPending){setInfo("Finish recording, printing, scanning, saving or archive work before changing audio devices.");return;}
  {const juce::ScopedLock l(lock);resetLocked();}
  struct Panel final:juce::Component{
   juce::AudioDeviceSelectorComponent selector;juce::TextButton remember{"Use and remember"};juce::Label status;
   Panel(juce::AudioDeviceManager& manager,std::function<void()> apply):selector(manager,0,2,2,2,false,false,true,false){
    addAndMakeVisible(selector);addAndMakeVisible(remember);addAndMakeVisible(status);status.setText("Changed routes remain muted until approved.",juce::dontSendNotification);
    remember.onClick=[this,apply]{try{apply();status.setText("Saved locally. Close to continue.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};setSize(570,470);
   }
   void resized()override{auto r=getLocalBounds().reduced(8);remember.setBounds(r.removeFromBottom(36));status.setBounds(r.removeFromBottom(35));selector.setBounds(r);}
  };
  auto safe=juce::Component::SafePointer<Player>(this);juce::DialogWindow::LaunchOptions o;o.content.setOwned(new Panel(deviceManager,[safe]{if(safe)safe->rememberActiveDevice();}));o.dialogTitle="Audio input / output";o.dialogBackgroundColour=juce::Colour(0xff222b28);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void refreshRecordInputs(){
  if(captureActive.load())return;
  auto profile=routeApproved.load()?activeDeviceProfile():nullptr;auto signature=profile?profile->toString():juce::String("unapproved");
  auto generation=recordDeviceGeneration.load();if(signature==recordRouteSignature&&generation==lastRecordDeviceGeneration)return;lastRecordDeviceGeneration=generation;recordRouteSignature=signature;++recordRouteRevision;rawMeterDisplay={};rawMeterPhysical={{-1,-1}};rawMeterDisplayAt=0;{const juce::ScopedLock l(lock);for(auto& m:rawInputMeters)m.reset();}
  int old=recordSource.getSelectedId();recordSource.clear(juce::dontSendNotification);
  if(profile){auto* dev=deviceManager.getCurrentAudioDevice();auto bits=dev->getActiveInputChannels();auto names=dev->getInputChannelNames();juce::StringArray selected;
   for(int i=0;i<names.size()&&i<256;++i)if(bits[i]){auto name=juce::String(i+1)+" · "+names[i];selected.add(name);recordSource.addItem(name+" (mono)",orion::monoInputId(i));}
   if(selected.size()==2)recordSource.addItem(selected.joinIntoString(" / ")+" (stereo)",1);
  }
  recordSource.addItem("Master output (stereo)",2);recordSource.addItem("Premaster (stereo)",3);
  recordSource.setTextWhenNothingSelected("Choose recording source");recordSource.setTooltip("Select the actual named physical input or internal mix bus. Reconfirm after a device change.");
  if(old==2||old==3)recordSource.setSelectedId(old,juce::dontSendNotification);
 }
 void showInputMeters(){
  struct Panel final:juce::Component,private juce::Timer{
   juce::Label heading,guide;std::array<juce::Label,2> names,stats;std::array<orion::InputReading,2> readings;juce::TextButton reset{"Reset peak / clip hold"};
   using Snapshot=std::pair<juce::StringArray,std::array<orion::InputReading,2>>;
   std::function<std::optional<Snapshot>()> read;std::function<void()> clear;
   Panel(std::function<std::optional<Snapshot>()> r,std::function<void()> c):read(std::move(r)),clear(std::move(c)){
    heading.setText("RAW PHYSICAL INPUTS — before recording effects",juce::dontSendNotification);heading.setFont(juce::FontOptions(18.f));addAndMakeVisible(heading);
    guide.setText("No software input monitoring is enabled by this meter. Use your interface's direct monitor when required. Avoid monitoring the same input twice.",juce::dontSendNotification);addAndMakeVisible(guide);
    for(int i=0;i<2;++i){addAndMakeVisible(names[i]);addAndMakeVisible(stats[i]);}addAndMakeVisible(reset);reset.onClick=[this]{clear();timerCallback();};setSize(660,280);startTimerHz(15);timerCallback();
   }
   void timerCallback()override{auto s=read();if(!s)return;readings=s->second;for(int i=0;i<2;++i){auto& v=readings[i];names[i].setText(i<s->first.size()?s->first[i]:"No approved input",juce::dontSendNotification);stats[i].setText(!v.measured?(juce::String("No fresh samples")+(v.clipped?"  CLIP":"")+(v.invalid?"  INVALID":"")):"Peak "+juce::String(orion::inputDb(v.peak),1)+" dBFS  |  RMS "+juce::String(orion::inputDb(v.rms),1)+"  |  Hold "+juce::String(orion::inputDb(v.held),1)+(v.clipped?"  CLIP":"")+(v.invalid?"  INVALID":v.signal()?"  SIGNAL":"  QUIET"),juce::dontSendNotification);stats[i].setColour(juce::Label::textColourId,v.clipped||v.invalid?juce::Colours::orange:juce::Colours::lightgrey);}repaint();}
   void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff181e1c));for(int i=0;i<2;++i){auto area=juce::Rectangle<int>(12,62+80*i,std::max(0,getWidth()-24),12);g.setColour(juce::Colour(0xff354137));g.fillRect(area);auto& v=readings[i];if(!v.measured)continue;auto fraction=std::clamp((orion::inputDb(v.peak)+60.f)/60.f,0.f,1.f);g.setColour(v.clipped?juce::Colours::orange:juce::Colour(0xff8ba77a));g.fillRect(area.withWidth(int(area.getWidth()*fraction)));auto held=std::clamp((orion::inputDb(v.held)+60.f)/60.f,0.f,1.f);g.setColour(juce::Colour(0xffe2cd99));g.fillRect(area.getX()+std::min(std::max(0,area.getWidth()-1),int(area.getWidth()*held)),area.getY(),1,area.getHeight());}}
   void resized()override{heading.setBounds(12,8,getWidth()-24,27);for(int i=0;i<2;++i){names[i].setBounds(12,36+80*i,getWidth()-24,23);stats[i].setBounds(12,75+80*i,getWidth()-24,28);}auto r=getLocalBounds().reduced(12);reset.setBounds(r.removeFromBottom(32));guide.setBounds(r.removeFromBottom(48));}
  };
  auto safe=juce::Component::SafePointer<Player>(this);
  auto panel=std::make_unique<Panel>([safe]()->std::optional<Panel::Snapshot>{if(!safe)return std::nullopt;juce::StringArray names;std::array<orion::InputReading,2> values{};if(!safe->audioReady())return Panel::Snapshot{names,values};auto* dev=safe->deviceManager.getCurrentAudioDevice();if(!dev)return Panel::Snapshot{names,values};auto all=dev->getInputChannelNames();bool fresh=orion::deviceMillis()-safe->rawMeterDisplayAt<=250;for(int i=0;i<2;++i){int physical=safe->rawMeterPhysical[size_t(i)];if(physical<0||physical>=all.size())break;names.add(juce::String(physical+1)+" · "+all[physical]);if(fresh)values[size_t(i)]=safe->rawMeterDisplay[size_t(i)];}return Panel::Snapshot{names,values};},[safe]{if(safe){safe->rawMeterResetPending=true;safe->rawMeterDisplay={};}});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION input meters";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 static uint64_t structuralSignature(orion::Rack rack){for(auto& p:rack.plugins)p.state.clear();return orion::recoverySignature("",orion::writeRack(rack));}
 static uint64_t fullSignature(const orion::Rack& rack){return orion::recoverySignature("",orion::writeRack(rack));}
 void clearSessionBaseline(){sessionChange.clear();baselineCompositionSignature=0;baselineToken.clear();changeCheckToken.clear();changeCheckedAt.clear();}
 void confirmSessionBaseline(const std::string& composition,const orion::Rack& rack){try{confirmSessionSignatures(composition,structuralSignature(rack),fullSignature(rack));}catch(...){clearSessionBaseline();}}
 void confirmSessionSignatures(const std::string& composition,uint64_t structure,uint64_t full){
  try{sessionChange.confirm(structure,full);baselineCompositionSignature=orion::recoverySignature(composition,"");baselineToken=juce::Uuid().toString();changeCheckedAt.clear();
#if ORION_EMBEDDED
   if(composer){juce::var msg(new juce::DynamicObject());auto* o=msg.getDynamicObject();o->setProperty("token",baselineToken);o->setProperty("composition",juce::String::fromUTF8(composition.data(),int(composition.size())));composer->emitEventIfBrowserIsVisible("orion-save-baseline",msg);}
#endif
  }catch(...){clearSessionBaseline();}
 }
 void refreshSessionChanges(){
  auto now=juce::Time::getMillisecondCounterHiRes();
  if(changeCheckToken.isNotEmpty()&&now-changeCheckAt>15000){changeCheckToken.clear();sessionChange.checked=false;setInfo("Session check timed out; saved state remains unverified.");}
  if(!sessionChange.baseline||now<nextStructuralCheck||saveHold()||!updateIdle()||scanActive)return;nextStructuralCheck=now+5000;
  try{sessionChange.native(structuralSignature(captureRack(false)));}catch(...){sessionChange.nativeKnown=false;sessionChange.checked=false;}
 }
 juce::String sessionChangeText()const{
  using S=orion::SessionChange::State;switch(sessionChange.state(saveHold(),changeCheckToken.isNotEmpty())){
   case S::Saving:return "SAVING";case S::Checking:return "CHECKING";case S::Failed:return "SAVE NOT COMPLETED";
   case S::Unsaved:return "NO VERIFIED BASELINE";case S::Modified:return "MODIFIED";case S::MatchAtCheck:return "MATCH AT CHECK "+changeCheckedAt;
   default:return "SAVED SNAPSHOT / CURRENT STATE UNVERIFIED";
  }
 }
 void requestSessionCheck(){
#if ORION_EMBEDDED
  if(!sessionChange.baseline||!composer){setInfo("Save a full session first to establish a comparison baseline.");return;}
  if(!transitionIdle()||changeCheckToken.isNotEmpty()){setInfo("Stop active work and close dialogs before checking plugin states.");return;}
  changeCheckToken=juce::Uuid().toString();changeCheckAt=juce::Time::getMillisecondCounterHiRes();composer->emitEventIfBrowserIsVisible("orion-request-change-check",changeCheckToken);
#else
  setInfo("Full session comparison requires the integrated editor.");
#endif
 }
 void refreshStudioState(){
  juce::String io="No active device";if(auto* dev=deviceManager.getCurrentAudioDevice()){auto names=[](const juce::StringArray& list,const juce::BigInteger& bits){juce::StringArray out;for(int i=0;i<list.size();++i)if(bits[i])out.add(list[i]);return out.isEmpty()?juce::String("none"):out.joinIntoString(", ");};io=dev->getName()+" | IN "+names(dev->getInputChannelNames(),dev->getActiveInputChannels())+" | OUT "+names(dev->getOutputChannelNames(),dev->getActiveOutputChannels());}
  const juce::ScopedTryLock l(lock);if(!l.isLocked())return;studioState.setTooltip((confirmedSaveRoot==juce::File()?juce::String("No confirmed session folder"):confirmedSaveRoot.getFullPathName())+"\n"+lastFullSave+"\nPlugin states are only verified at explicit or recovery checks. Close remains protected.");studioState.setText(io+" | "+routeNotice+"\n"+(captureActive.load()?"RECORDING":printing?"PRINTING":transport?"PLAYING":countIn.active?"COUNT-IN":reviewPlaying?"REVIEW":"STOPPED")+" | "+(confirmedSaveRoot==juce::File()?juce::String("No session folder"):confirmedSaveRoot.getFileName())+" | "+sessionChangeText(),juce::dontSendNotification);
 }
 void showTrackChain(){
  if(!loaded){setInfo("Open a project or send an arrangement first.");return;}auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component,private juce::Timer{
   juce::Label title,stages[4],take,output;std::array<juce::TextButton,10> slots;juce::TextButton patch{"Detailed patchbay"};std::function<juce::String(int)> read;std::function<void(int)> choose;
   Panel(std::function<juce::String(int)> r,std::function<void(int)> c):read(std::move(r)),choose(std::move(c)){addAndMakeVisible(title);addAndMakeVisible(take);addAndMakeVisible(output);addAndMakeVisible(patch);const char* names[]={"INSTRUMENT LAYERS","RECORDING INSERTS","DRY / WET TAKE","MIX INSERTS"};for(int i=0;i<4;i++){addAndMakeVisible(stages[i]);stages[i].setText(names[i],juce::dontSendNotification);}for(int i=0;i<10;i++){addAndMakeVisible(slots[i]);slots[i].setWantsKeyboardFocus(true);slots[i].onClick=[this,i]{choose(i);};}patch.onClick=[this]{choose(10);};setSize(680,380);timerCallback();startTimerHz(3);}
   void timerCallback()override{title.setText(read(-1),juce::dontSendNotification);for(int i=0;i<10;i++){auto text=read(i);if(slots[i].getButtonText()!=text)slots[i].setButtonText(text);slots[i].setTooltip(text);}take.setText(read(-2),juce::dontSendNotification);output.setText(read(-3),juce::dontSendNotification);}
   void resized()override{auto r=getLocalBounds().reduced(12);title.setBounds(r.removeFromTop(34));auto row=[&](int first,int count){auto a=r.removeFromTop(43);for(int i=0;i<count;i++)slots[first+i].setBounds(a.removeFromLeft(a.getWidth()/(count-i)).reduced(2));};stages[0].setBounds(r.removeFromTop(24));row(0,4);stages[1].setBounds(r.removeFromTop(24));row(4,4);stages[2].setBounds(r.removeFromTop(24));take.setBounds(r.removeFromTop(30));stages[3].setBounds(r.removeFromTop(24));row(8,2);output.setBounds(r.removeFromTop(30));patch.setBounds(r.removeFromTop(32));}
  };
  const int track=chosenTrack;const auto revision=clipRevision;
  auto panel=new Panel([safe,track,revision](int i)->juce::String{if(!safe||safe->clipRevision!=revision)return "Session changed — reopen chain";auto& c=safe->channels[track];if(i==-1)return "Track "+juce::String(track+1)+" · "+(track<int(safe->trackNames.size())?juce::String(safe->trackNames[track]):juce::String());if(i==-2){int takes=0,dry=0;for(auto& a:safe->audioClips)if(a.spec.track==track&&a.spec.take){++takes;dry+=!a.spec.dryPath.empty();}return juce::String(c.committed?"Committed wet take":"Live source")+" | "+juce::String(takes)+" take(s), "+juce::String(dry)+" dry/wet pair(s)";}if(i==-3)return c.group>=0?"OUTPUT → Group "+juce::String(c.group+1)+" → master":"OUTPUT → master";auto& slot=i<4?instrumentSlot(c,i):i<8?c.rec[i-4]:c.fx[i-8];return juce::String(i<4?i+1:i<8?i-3:i-7)+" · "+(slot.deferred?slot.description.name+" (deferred)":slot.instance?slot.instance->getName():juce::String("+ Add VST3"));},[safe,track,revision](int i){if(!safe||safe->clipRevision!=revision||!safe->mixEditable())return;if(i==10){safe->showPatchbay();return;}safe->chosenTrack=track;safe->trackChoice.setSelectedId(track+1,juce::dontSendNotification);safe->slotChoice.setSelectedId(orion::chainSlotIds[size_t(i)],juce::dontSendNotification);safe->refreshMixer();safe->showPluginLibrary();});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel);o.dialogTitle="ORION / Track signal chain";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void refreshMixer(){auto& c=channels[chosenTrack].mix;fader.setValue(c.gain,juce::dontSendNotification);panFader.setValue(c.pan,juce::dontSendNotification);sendFader.setValue(c.send,juce::dontSendNotification);masterFader.setValue(masterGain,juce::dontSendNotification);muteButton.setToggleState(c.mute,juce::dontSendNotification);soloButton.setToggleState(c.solo,juce::dontSendNotification);auto* sl=selectedSlot();pluginInfo.setText(juce::String(channels[chosenTrack].committed?"TAKE | ":"SOURCE | ")+(sl&&sl->deferred?sl->description.name+" (DEFERRED: "+sl->deferReason+")":sl&&sl->instance?sl->instance->getName()+(sl->ready?"":" (unavailable)"):"Empty slot"),juce::dontSendNotification);pluginUI.setEnabled(sl&&sl->instance);unload.setEnabled(sl&&sl->instance&&!loadingPlugin);loadPlugin.setEnabled(sl&&!loadingPlugin);refreshParameters();}
 void updateTracks(){trackChoice.clear(juce::dontSendNotification);for(int i=0;i<int(session.tracks.size());i++)trackChoice.addItem(i<int(trackNames.size())&&!trackNames[i].empty()?juce::String(i+1)+" · "+juce::String::fromUTF8(trackNames[i].c_str()):"Track "+juce::String(i+1),i+1);chosenTrack=std::clamp(chosenTrack,0,std::max(0,int(session.tracks.size())-1));trackChoice.setSelectedId(chosenTrack+1,juce::dontSendNotification);trackChoice.setEnabled(loaded);refreshMixer();}
 static Slot& instrumentSlot(Channel& c,int layer){return layer==0?c.synth:c.extraSynth[size_t(layer-1)];}
 static const Slot& instrumentSlot(const Channel& c,int layer){return layer==0?c.synth:c.extraSynth[size_t(layer-1)];}
 static bool hasInstrument(const Channel& c){for(int k=0;k<4;k++)if((instrumentSlot(c,k).ready&&instrumentSlot(c,k).instance)||instrumentSlot(c,k).deferred)return true;return false;}
 int selectedLayer()const {auto id=slotChoice.getSelectedId();return id==1?0:id>=10&&id<=12?id-9:-1;}
 void resetLocked(){transport=false;externalStarted=false;clipIndexValid=false;archiveReviewToken=0;reviewPlaying=false;reviewFailed=false;reviewReaders.clear();countIn.clear();rehearsal=false;passage.clear();readAhead.clear();diskFault=false;stopHardware();syncLost=false;renderFault=false;renderNotice=false;syncNotice=false;midiInputQueue.reset(sampleRate);if(printing)printing->failed=true;transport=false;externalStarted=false;automationFrame=0;latencyFault=false;latencyNotice=false;eachSlot([&](Slot& sl,bool){restoreBaselines(sl);});engine->stop();for(auto& c:channels){for(auto& m:c.midi)m.reset();c.inputAlign.clear();c.preMixAlign.clear();c.tapeAlign.clear();c.tapeTrack.clear();c.micStrip.clear();for(auto& path:c.bleedPaths)path.clear();for(auto& paths:c.roomPaths)for(auto& path:paths)path.clear();c.mix.reset();c.align.clear();c.clipAlign.clear();}eachSlot([](Slot& sl,bool){for(auto& d:sl.outputAlign)d.clear();sl.keyAlign.clear();sl.audition.resetDelay();if(sl.instance&&sl.ready)sl.instance->reset();});for(auto& g:groups)g.align.clear();directAlign.clear();preMeter.reset();postMeter.reset();overload=false;sendDelay->reset(sampleRate);}
 void rebuildLocked(){resetLocked();if(!loaded)return;auto s=session;std::array<orion::Performer,16> performers{};for(size_t i=0;i<s.tracks.size();i++){performers[i]=channels[i].performer;auto& c=channels[i];s.tracks[i].volume=1;s.tracks[i].pan=0;if(c.committed||hasInstrument(c)){s.notes.erase(std::remove_if(s.notes.begin(),s.notes.end(),[&](auto& n){return n.track==int(i);}),s.notes.end());if(!c.committed)for(int k=0;k<4;k++)if(instrumentSlot(c,k).ready)c.midi[k].load(session,int(i),sampleRate,c.layers[k],c.performer,ensembleSeed);}}engine->load(std::move(s),sampleRate,performers,ensembleSeed);}
 static int slotLatency(const Slot& sl) noexcept {return sl.ready&&sl.instance?sl.instance->getLatencySamples():0;}
 bool groupLatencies(std::array<int,4>& out)const noexcept {for(int i=0;i<4;i++){int a=slotLatency(groups[i].fx[0]),b=slotLatency(groups[i].fx[1]);if(a<0||b<0||int64_t(a)+b>orion::maxCompensation)return false;out[i]=a+b;}return true;}
 int sourceLatency()const noexcept {
  int max=0;for(size_t i=0;i<session.tracks.size();i++)if(!channels[i].committed)for(int k=0;k<4;k++){int v=slotLatency(instrumentSlot(channels[i],k));if(v<0||v>orion::maxCompensation)return -1;max=std::max(max,v);}return max;
 }
 bool rawRecordingLatencies(std::array<int,16>& raw,int& boundary)const noexcept{
  int global=sourceLatency();if(global<0)return false;boundary=0;
  for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];int64_t n=c.committed?0:global;if(!c.committed)for(auto& sl:c.rec){int v=slotLatency(sl);if(v<0||v>orion::maxCompensation)return false;n+=v;}if(n>orion::maxCompensation)return false;raw[i]=int(n);boundary=std::max(boundary,raw[i]);}return true;
 }
 bool readLatencies(std::array<int,16>& synth,std::array<int,16>& effects,int& master)const noexcept {
  auto valid=[](int v){return v>=0&&v<=orion::maxCompensation;};
  std::array<int,16> raw{};int boundary=0;if(!rawRecordingLatencies(raw,boundary))return false;
  for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];int a=c.committed?0:tape.enabled?boundary+orion::tapeLatency(sampleRate):raw[i];int b=slotLatency(c.fx[0]),d=slotLatency(c.fx[1]);if(!valid(a)||!valid(b)||!valid(d)||int64_t(b)+d>orion::maxCompensation)return false;synth[i]=a;effects[i]=b+d;}
  int a=slotLatency(masterFx[0]),b=slotLatency(masterFx[1]);if(!valid(a)||!valid(b)||int64_t(a)+b>orion::maxCompensation)return false;std::array<int,4> gl{};if(!groupLatencies(gl))return false;master=a+b+*std::max_element(gl.begin(),gl.end());return master<=orion::maxCompensation;
 }
 static orion::BusTopology pluginBuses(const juce::AudioPluginInstance& p) noexcept{
  orion::BusTopology result;
  for(bool input:{true,false}){auto& buses=input?result.inputs:result.outputs;for(int i=0;i<p.getBusCount(input);++i){int n=p.getChannelCountOfBus(input,i);if(i<int(buses.size()))buses[size_t(i)]=n;else if(n!=0)result.extraEnabled=true;}}
  return result;
 }
 static orion::InsertTiming insertTiming(const Slot& sl) noexcept{
  if(!sl.ready||!sl.instance)return {};
  return {slotLatency(sl),sl.instance->getTotalNumInputChannels(),sl.instance->getTotalNumOutputChannels()};
 }
 static bool insertUnchanged(const Slot& sl) noexcept{
  if(!sl.ready||!sl.instance)return sl.plannedInsert.inputs==0;
  return sl.plannedInsert.matches(insertTiming(sl))&&sl.plannedBuses.matches(pluginBuses(*sl.instance),false);
 }
 bool latencyUnchanged()const noexcept {
  for(size_t i=0;i<session.tracks.size();i++){const auto& c=channels[i];if(!c.committed)for(const auto& sl:c.rec)if(!insertUnchanged(sl))return false;for(const auto& sl:c.fx)if(!insertUnchanged(sl))return false;}
  for(const auto& g:groups)for(const auto& sl:g.fx)if(!insertUnchanged(sl))return false;
  for(const auto& sl:masterFx)if(!insertUnchanged(sl))return false;
  for(size_t i=0;i<session.tracks.size();i++)if(!channels[i].committed)for(int k=0;k<4;k++){auto& sl=instrumentSlot(channels[i],k);if(slotLatency(sl)!=channels[i].plannedLayerLatency[k])return false;if(sl.ready&&sl.instance){if(!sl.plannedBuses.matches(pluginBuses(*sl.instance),true)||sl.instance->getTotalNumOutputChannels()>16)return false;}}
  std::array<int,4> gl{};if(!groupLatencies(gl)||gl!=groupTiming.latency)return false;
  if(tape.enabled){std::array<int,16> raw{};int boundary=0;if(!rawRecordingLatencies(raw,boundary)||raw!=tapeRawLatency||boundary!=tapeBoundary)return false;}
  std::array<int,16> synth{},fx{};int master=0;if(!readLatencies(synth,fx,master)||master!=latencyPlan.master||latencyPlan.tracks!=int(session.tracks.size()))return false;
  for(size_t i=0;i<session.tracks.size();i++){if(synth[i]!=latencyPlan.instrument[i]||fx[i]!=mixTiming.effect[i])return false;for(auto& sl:channels[i].fx)if(sl.ready&&sl.instance&&(sl.plannedFxLatency!=slotLatency(sl)||sl.keyChannels!=sl.instance->getTotalNumInputChannels()-2||sl.instance->getTotalNumOutputChannels()!=2))return false;}return true;
 }
 void prepareLatency(){std::array<int,16> synth{},fx{};int master=0;if(!readLatencies(synth,fx,master))throw std::runtime_error("Plugin latency exceeds supported bounds.");
  auto timing=orion::planMixTiming(int(session.tracks.size()),synth,fx,master);auto plan=timing.final;
  eachSlot([&](Slot& sl,bool instrument){if(sl.ready&&sl.instance){sl.plannedBuses=pluginBuses(*sl.instance);if(!sl.plannedBuses.valid(instrument))throw std::runtime_error("Unsupported plugin bus topology; inspect routing.");}else sl.plannedBuses={};if(!instrument){sl.plannedInsert=insertTiming(sl);if(sl.ready&&sl.instance&&!sl.plannedInsert.validEffect())throw std::runtime_error("Unsupported insert channel layout or latency; inspect plugin routing.");}});
  int global=sourceLatency();size_t budget=0;tapeRawLatency={};if(!rawRecordingLatencies(tapeRawLatency,tapeBoundary))throw std::runtime_error("Invalid recording latency");
  auto reserveDelay=[&](orion::StereoDelay& d,int n){budget+=size_t(n)*2*sizeof(float);if(budget>128*1024*1024)throw std::runtime_error("Compensation buffers exceed 128 MiB; simplify routing.");d.prepare(n);};
  for(size_t i=0;i<channels.size();i++){auto& c=channels[i];bool active=i<session.tracks.size()&&!c.committed;reserveDelay(c.align,plan.channelDelay[i]);reserveDelay(c.clipAlign,plan.clipDelay[i]);reserveDelay(c.inputAlign,active?global:0);reserveDelay(c.preMixAlign,timing.pre[i]);reserveDelay(c.tapeAlign,active&&tape.enabled?tapeBoundary-tapeRawLatency[i]:0);if(active&&tape.enabled){budget+=size_t(orion::tapeBufferSize(sampleRate))*2*sizeof(float);if(budget>128*1024*1024)throw std::runtime_error("Tape and compensation buffers exceed 128 MiB.");}c.tapeTrack.prepare(sampleRate,active&&tape.enabled);c.micStrip.prepare(active?c.microphones:orion::MicSettings{},sampleRate);c.soundcheck.prepare(c.calibration,sampleRate);
   for(int source=0;source<16;source++){auto& r=c.bleed[source];bool on=active&&source<int(session.tracks.size())&&!channels[source].committed&&r.gain>0;orion::validateBleed(r,source,int(i),int(session.tracks.size()));if(on){budget+=size_t(std::llround(r.delayMs*sampleRate/1000))*2*sizeof(float);if(budget>128*1024*1024)throw std::runtime_error("Compensation and spill buffers exceed 128 MiB.");}c.bleedPaths[source].prepare(r,sampleRate,on);
    auto paths=orion::roomRoutes(room,channels[source].placement,c.placement,size_t(source)==i);
    for(int k=0;k<orion::roomPathCount;k++){auto& p=paths[k];bool enabled=active&&source<int(session.tracks.size())&&!channels[source].committed&&p.gain>0;if(enabled){budget+=size_t(std::llround(p.delayMs*sampleRate/1000))*2*sizeof(float);if(budget>128*1024*1024)throw std::runtime_error("Room and compensation buffers exceed 128 MiB.");}c.roomPaths[source][k].prepare(p,sampleRate,enabled);}
   }
   int upstream=0;for(int k=0;k<2;k++){auto& sl=c.fx[k];auto& route=c.sidechains[k];sl.plannedFxLatency=slotLatency(sl);sl.keyChannels=sl.ready&&sl.instance?sl.instance->getTotalNumInputChannels()-2:0;if(i<session.tracks.size()){orion::validateSidechain(route,int(session.tracks.size()),int(i));if(route.source>=0&&!sl.deferred&&(sl.keyChannels<1||sl.keyChannels>2))throw std::runtime_error("Assigned sidechain input unavailable; inspect Sidechain.");}reserveDelay(sl.keyAlign,route.source>=0?upstream:0);upstream+=sl.plannedFxLatency;}
   for(int k=0;k<4;k++){auto& sl=instrumentSlot(c,k);bool ready=active&&sl.ready&&bool(sl.instance);c.plannedLayerLatency[k]=ready?slotLatency(sl):0;
    sl.busChannels.fill(0);for(int b=0;b<8;b++){int delay=0;if(ready&&b<sl.instance->getBusCount(false)){int ch=sl.instance->getChannelCountOfBus(false,b);sl.busChannels[b]=ch;int dest=orion::outputTarget(c.outputs[k][b],int(i));if(dest>=0&&(ch!=1&&ch!=2))throw std::runtime_error("A configured microphone output is unavailable; inspect Mic outputs.");if(ch&&dest>=0&&dest<int(session.tracks.size())&&!channels[dest].committed)delay=global-c.plannedLayerLatency[k];}else if(ready&&orion::outputTarget(c.outputs[k][b],int(i))>=0)throw std::runtime_error("A configured microphone output no longer exists; inspect Mic outputs.");reserveDelay(sl.outputAlign[b],delay);}
   }
  }std::array<int,4> gl{};if(!groupLatencies(gl))throw std::runtime_error("Invalid group latency");auto gt=orion::planGroups(gl);for(int i=0;i<4;i++)reserveDelay(groups[i].align,gt.delay[i]);reserveDelay(directAlign,gt.maximum);groupTiming=gt;latencyPlan=plan;mixTiming=timing;eachSlot([&](Slot& sl,bool synth){if(!synth){int delay=(sl.audition.enabled||sl.wet<1.f)?slotLatency(sl):0;reserveDelay(sl.audition.reference,delay);sl.audition.latency=delay;if(sl.audition.enabled&&!sl.audition.bypass)sl.audition.clearMeters();}});
 }
 bool startLocked(bool sendHardware=true){if(!loaded||printing||vinylActive||scanActive||loadingPlugin||saveHold()||recallBlocked())return false;if(!audioReady()){setInfo("Audio device unavailable; open Audio input / output and wait for callbacks.");return false;}try{resetLocked();eachSlot([&](Slot& sl,bool){captureBaselines(sl);});prepareLatency();prepareReadAhead();if(sendHardware){if(currentHardwarePreflight().missingOutput())throw std::runtime_error("External MIDI output unavailable; open Hardware MIDI and apply the intended port.");scheduleHardware();}engine->start();transport=true;return true;}catch(const std::exception& e){stopForDeviceFaultLocked();setInfo("Playback not started: "+juce::String(e.what()));return false;}catch(...){stopForDeviceFaultLocked();setInfo("Playback not started: unexpected audio graph fault.");return false;}}


 bool configurePlugin(juce::AudioPluginInstance& p,bool isInstrument){
  auto layout=p.getBusesLayout();if(layout.outputBuses.isEmpty())return false;
  if(!isInstrument){
   if(layout.inputBuses.isEmpty())return false;
   for(int b=1;b<layout.outputBuses.size();b++)layout.outputBuses.set(b,juce::AudioChannelSet::disabled());
   for(int b=1;b<layout.inputBuses.size();b++)layout.inputBuses.set(b,juce::AudioChannelSet::disabled());
   layout.outputBuses.set(0,juce::AudioChannelSet::stereo());layout.inputBuses.set(0,juce::AudioChannelSet::stereo());
   if(!p.setBusesLayout(layout))return false;
   if(layout.inputBuses.size()>1){auto candidate=layout;candidate.inputBuses.set(1,juce::AudioChannelSet::stereo());if(p.setBusesLayout(candidate))layout=candidate;else{candidate.inputBuses.set(1,juce::AudioChannelSet::mono());if(p.setBusesLayout(candidate))layout=candidate;}}
   if(p.getTotalNumInputChannels()<2||p.getTotalNumInputChannels()>4||p.getTotalNumOutputChannels()!=2)return false;
  }
  else {
   for(int b=0;b<layout.inputBuses.size();b++)layout.inputBuses.set(b,juce::AudioChannelSet::disabled());
   for(int b=1;b<layout.outputBuses.size();b++)layout.outputBuses.set(b,juce::AudioChannelSet::disabled());
   layout.outputBuses.set(0,juce::AudioChannelSet::stereo());
   if(!p.setBusesLayout(layout)){layout.outputBuses.set(0,juce::AudioChannelSet::mono());if(!p.setBusesLayout(layout))return false;}
   for(int b=1;b<std::min(8,layout.outputBuses.size());b++){auto candidate=layout;candidate.outputBuses.set(b,juce::AudioChannelSet::stereo());if(p.setBusesLayout(candidate)){layout=candidate;continue;}candidate.outputBuses.set(b,juce::AudioChannelSet::mono());if(p.setBusesLayout(candidate))layout=candidate;}
   if(p.getTotalNumInputChannels()!=0||p.getTotalNumOutputChannels()<1||p.getTotalNumOutputChannels()>16)return false;
  }
  if(!pluginBuses(p).valid(isInstrument))return false;p.setRateAndBufferSizeDetails(sampleRate,maxBlock);p.prepareToPlay(sampleRate,maxBlock);return pluginBuses(p).valid(isInstrument);
 }

 static juce::File libraryFile(){return studioProfileDirectory().getChildFile("Plugin library.txt");}
 static juce::File pluginSessionFile(){return libraryFile().getSiblingFile("Plugin session pending.txt");}
 void recoverPluginSession(){
  if(!libraryLockHeld)return;auto f=pluginSessionFile();if(!f.exists()&&!std::filesystem::is_symlink(std::filesystem::u8path(f.getFullPathName().toStdString())))return;pluginRecoveryPending=true;
  try{if(!f.existsAsFile()||f.getSize()<1||uint64_t(f.getSize())>orion::libraryFileLimit||std::filesystem::is_symlink(std::filesystem::u8path(f.getFullPathName().toStdString())))throw std::runtime_error("Unsafe or oversized plugin session journal");previousPlugins=orion::readPluginCrashJournal(f.loadFileAsString().toStdString());}catch(const std::exception& e){recoveryJournalError=juce::String(e.what());}
  setInfo("Previous plugin session did not close cleanly. Use Safe rack / Diagnostics to recover.");
 }
 void markPluginSession(const std::string& key){
  if(pluginRecoveryPending||!libraryWritable||!libraryLockHeld)throw std::runtime_error("Plugin recovery gate active; inspect Diagnostics or use Safe open");
  if(sessionPlugins.candidates.count(key))return;auto next=sessionPlugins;next.add(key);auto file=pluginSessionFile();if(!file.getParentDirectory().createDirectory().wasOk())throw std::runtime_error("Cannot create plugin session journal directory");auto bytes=orion::writePluginCrashJournal(next);juce::TemporaryFile temp(file);if(!temp.getFile().replaceWithData(bytes.data(),bytes.size())||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot write plugin crash journal");sessionPlugins=std::move(next);
 }
 void acknowledgePluginRecovery(){
  if(!pluginRecoveryPending)return;if(!libraryLockHeld)throw std::runtime_error("Another instance owns the plugin library; close it first");if(!libraryWritable)throw std::runtime_error("Plugin library is read-only: "+libraryError.toStdString());if(printing||captureActive.load()||loadingPlugin||transport||countIn.active||reviewPlaying||scanActive)throw std::runtime_error("Stop playback, recording, review and scanning first");
  auto f=pluginSessionFile();auto archived=f.getSiblingFile("Plugin session report "+juce::Uuid().toString()+".txt");orion::archivePluginCrashJournal(fsPath(f),fsPath(archived));pluginRecoveryPending=false;previousPlugins={};recoveryJournalError.clear();setInfo("Recovery gate released; quarantined plugins still require individual retry.");
 }
 static std::string libraryKey(const juce::File& file){return file.getFullPathName().toStdString();}
 void persistLibrary(){
  if(!libraryWritable)throw std::runtime_error("Plugin library unavailable; close other ORION instances or repair the library file.");
  auto file=libraryFile();if(!file.getParentDirectory().createDirectory().wasOk())throw std::runtime_error("Cannot create plugin library directory");
  juce::TemporaryFile temp(file);std::ofstream out(std::filesystem::u8path(temp.getFile().getFullPathName().toStdString()),std::ios::binary|std::ios::trunc);orion::writeLibrary(out,library);out.close();if(!out||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot persist plugin loading journal");
 }
 void initializeLibrary(){
  libraryLockHeld=libraryLock.enter(0);libraryWritable=libraryLockHeld;if(!libraryWritable){setInfo("Another ORION instance owns the plugin library; safe opening remains available.");return;}
  try{auto file=libraryFile();if(file.exists()){if(!file.existsAsFile()||file.getSize()<1||uint64_t(file.getSize())>orion::libraryFileLimit)throw std::runtime_error("Invalid plugin library size");std::ifstream in(std::filesystem::u8path(file.getFullPathName().toStdString()),std::ios::binary);library=orion::readLibrary(in);if(library.recover()){persistLibrary();setInfo("Interrupted plugin loads quarantined; inspect Plugin library.");}}}
  catch(const std::exception& e){libraryWritable=false;libraryError=juce::String(e.what());setInfo("Plugin library disabled: "+libraryError);}
  recoverPluginSession();try{pluginDiscovery.read(libraryFile().getSiblingFile("Plugin discovery.xml"));}catch(const std::exception& e){setInfo("Plugin discovery cache ignored: "+juce::String(e.what()));}
 }
 void beginLibraryLoad(const std::string& path,bool liveSession=true){
  if(!libraryWritable)throw std::runtime_error("Plugin library unavailable; use safe opening.");if(pluginRecoveryPending)throw std::runtime_error("Previous session interrupted; review Diagnostics before enabling plugins");if(library.blocked(path))throw std::runtime_error("Plugin quarantined; explicitly allow retry");if(liveSession)markPluginSession(path);auto previous=library;library.begin(path,juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString());try{persistLibrary();}catch(const std::exception& e){library=std::move(previous);libraryWritable=false;libraryError=juce::String(e.what());throw;}
 }
 void finishLibraryLoad(const std::string& path,orion::PluginResult result,const juce::String& detail)noexcept{
  try{library.finish(path,result,detail.toStdString());persistLibrary();}catch(const std::exception& e){libraryWritable=false;libraryError=juce::String(e.what());setInfo("Plugin journal update failed: "+libraryError);}catch(...){libraryWritable=false;libraryError="Unknown journal write failure";setInfo(libraryError);}
 }
 void identifyLibraryPlugin(const std::string& path,const juce::PluginDescription& d){auto& e=library.ensure(path);e.name=d.name.toStdString().substr(0,512);e.type=d.isInstrument?1:0;}
 void saveDiscovery(){if(!libraryWritable)throw std::runtime_error("Plugin library is read-only");pluginDiscovery.write(libraryFile().getSiblingFile("Plugin discovery.xml"));}
 void failComponent(const std::string& key,const juce::PluginDescription& desc,orion::PluginResult prior,const juce::String& reason){
  try{auto old=pluginDiscovery;pluginDiscovery.fail(desc,reason);try{saveDiscovery();}catch(...){pluginDiscovery=std::move(old);throw;}finishLibraryLoad(key,prior==orion::PluginResult::Ready?prior:orion::PluginResult::Unknown,"Component "+desc.name+" failed: "+reason);}
  catch(...){finishLibraryLoad(key,orion::PluginResult::Failed,"Cannot persist component failure; bundle quarantined for safety");}
 }
 void acceptScannedBundle(const juce::File& file,const std::vector<juce::PluginDescription>& found,orion::DiscoveryCache& staged,orion::PluginResult previous){
  auto key=libraryKey(file);auto next=staged;next.eraseBundle(file.getFullPathName());for(const auto& desc:found){if(desc.fileOrIdentifier!=file.getFullPathName())throw std::runtime_error("Unexpected component bundle identity");next.put(desc);}next.pruneFailures();
  auto old=pluginDiscovery;pluginDiscovery=next;try{saveDiscovery();}catch(...){pluginDiscovery=std::move(old);throw;}
  staged=std::move(next);auto& e=library.ensure(key);if(found.size()==1)identifyLibraryPlugin(key,found.front());else{e.name=file.getFileNameWithoutExtension().toStdString().substr(0,512);e.type=-1;}
  finishLibraryLoad(key,previous,"Discovered "+juce::String(int(found.size()))+" component(s) in separate process; compatibility not tested");
 }
 void showPluginLibrary(){
  if(!updateIdle()||saveHold()||scanActive||vinylPending){setInfo("Stop active studio work before opening the plugin library.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=pluginRevision,sessionRevision=clipRevision;auto* target=loaded&&!recallBlocked()?selectedSlot():nullptr;
  struct Panel final:juce::Component,private juce::Timer{
   juce::TextEditor search,detail,status;juce::ComboBox filter,choices;juce::TextButton load{"Load selected"},browse{"Browse VST3"},scan{"Scan installed"},custom{"Add scan folder"},cancel{"Cancel scan"},fav{"Favourite"},retry{"Allow retry"},quarantine{"Quarantine"},recover{"Acknowledge recovery"},resume{"Resume scan"};juce::Label targetLabel;
   juce::Component::SafePointer<Player> player;uint64_t revision,sessionRevision;Slot* target;bool instrument,scanning=false,waitingLoad=false;std::shared_ptr<std::atomic<bool>> enumerationCancel;size_t at=0,failures=0,skipped=0;juce::String lastScanFailure;std::vector<juce::File> paths;orion::DiscoveryCache staged;std::unique_ptr<orion::BundleScanner> worker;orion::PluginResult scanPrior=orion::PluginResult::Unknown;std::vector<juce::PluginDescription> visible;std::vector<std::string> unresolved;std::unique_ptr<juce::FileChooser> chooser;
   Panel(juce::Component::SafePointer<Player> p,uint64_t rev,uint64_t session,Slot* t,bool synth):player(p),revision(rev),sessionRevision(session),target(t),instrument(synth){
    for(auto* c:std::array<juce::Component*,16>{&search,&detail,&filter,&choices,&load,&browse,&scan,&custom,&cancel,&fav,&retry,&quarantine,&status,&targetLabel,&recover,&resume})addAndMakeVisible(*c);
    targetLabel.setText(target?"Target: "+p->trackChoice.getText()+" / "+p->slotChoice.getText():juce::String("Discovery only — open a session and select an insert to load plugins."),juce::dontSendNotification);
    search.setTextToShowWhenEmpty("Search name, vendor or path",juce::Colours::grey);filter.addItem("Selected slot type",1);filter.addItem("Favourites",2);filter.addItem("Quarantined / failed",3);filter.addItem("All components",4);filter.setSelectedId(target?1:4);detail.setMultiLine(true);detail.setReadOnly(true);status.setMultiLine(true);status.setReadOnly(true);status.setScrollbarsShown(true);search.onTextChange=[this]{refresh();};filter.onChange=[this]{refresh();};choices.onChange=[this]{describe();};
    load.onClick=[this]{try{if(!valid())throw std::runtime_error("Target changed; reopen picker");int i=choices.getSelectedId()-1;if(i<0)return;if(i<int(visible.size())){if(!target)throw std::runtime_error("Open a session and select an insert before loading");auto desc=visible[size_t(i)];waitingLoad=true;player->installPlugin(juce::File(desc.fileOrIdentifier),desc);load.setEnabled(false);startTimer(80);}else start({juce::File(juce::String(unresolved.at(size_t(i)-visible.size())))});}catch(const std::exception& e){waitingLoad=false;describe();report(e.what());}};
    scan.onClick=[this]{try{startFolders(player->pluginDiscovery.folders());}catch(const std::exception& e){report(e.what());}};
    recover.onClick=[this]{try{player->acknowledgePluginRecovery();report("Recovery cleared; individual quarantine retained.");refresh();}catch(const std::exception& e){report(e.what());}};resume.onClick=[this]{try{startFolders(player->pluginDiscovery.folders(),true);}catch(const std::exception& e){report(e.what());}};browse.onClick=[this]{pick(false);};custom.onClick=[this]{pick(true);};cancel.onClick=[this]{finish(false);};fav.onClick=[this]{edit(1);};retry.onClick=[this]{edit(2);};quarantine.onClick=[this]{edit(3);};setSize(780,550);refresh();if(player->pluginRecoveryPending)report("Recovery active. Review Diagnostics and acknowledge here before scanning.");
   }
   ~Panel()override{stopTimer();if(enumerationCancel)enumerationCancel->store(true);cancelWorker();if(scanning&&player)player->scanActive=false;}
   bool valid()const{return player&&player->pluginRevision==revision&&player->clipRevision==sessionRevision&&(!target||player->selectedSlot()==target)&&!player->saveHold()&&!player->vinylPending&&!player->recordingChooserPending&&!player->captureActive.load()&&!player->printing&&!player->loadingPlugin&&!player->transport&&!player->countIn.active&&!player->reviewPlaying&&!player->vinylDeskOpen;}
   void report(juce::String message){status.setText(message,false);status.setCaretPosition(0);}
   std::string key()const{int i=choices.getSelectedId()-1;if(i<0)return {};return i<int(visible.size())?visible[size_t(i)].fileOrIdentifier.toStdString():unresolved.at(size_t(i)-visible.size());}
   void refresh(){if(!player)return;auto oldKey=key();std::optional<juce::PluginDescription> selected;int before=choices.getSelectedId()-1;if(before>=0&&before<int(visible.size()))selected=visible[size_t(before)];visible.clear();unresolved.clear();choices.clear(juce::dontSendNotification);int mode=filter.getSelectedId();auto query=search.getText();int select=0;auto accept=[&](const std::string& path){auto* e=player->library.find(path);return mode==2?e&&e->favourite:mode==3?player->library.blocked(path):true;};
    for(auto& d:player->pluginDiscovery.components){auto path=d.fileOrIdentifier.toStdString();if((mode==3?!(player->library.blocked(path)||player->pluginDiscovery.failure(d).isNotEmpty()):!accept(path))||(target&&mode!=4&&mode!=3&&d.isInstrument!=instrument))continue;auto label=d.name+" — "+d.manufacturerName+" ["+(d.isInstrument?"Instrument":"Effect")+"]";if(query.isNotEmpty()&&!label.containsIgnoreCase(query)&&!d.fileOrIdentifier.containsIgnoreCase(query))continue;visible.push_back(d);choices.addItem(label,int(visible.size()));if(selected&&orion::sameComponent(*selected,d))select=int(visible.size());}
    for(auto& e:player->library.entries){if(!accept(e.path)||std::any_of(player->pluginDiscovery.components.begin(),player->pluginDiscovery.components.end(),[&](auto& d){return d.fileOrIdentifier.toStdString()==e.path;}))continue;auto label=juce::String(e.name.empty()?e.path:e.name)+" (discover components)";if(query.isNotEmpty()&&!label.containsIgnoreCase(query)&&!juce::String(e.path).containsIgnoreCase(query))continue;unresolved.push_back(e.path);int id=int(visible.size()+unresolved.size());choices.addItem(label,id);if(!selected&&e.path==oldKey)select=id;}
    if(choices.getNumItems())choices.setSelectedId(select?select:1,juce::dontSendNotification);describe();
   }
   void describe(){if(!player)return;auto path=key();int i=choices.getSelectedId()-1;bool component=i>=0&&i<int(visible.size());auto* e=player->library.find(path);juce::String msg=path.empty()?"No matching plugins. Scan installed folders or browse a trusted bundle.":juce::String(path);if(component){auto& d=visible[size_t(i)];msg<<"\n"<<d.name<<" / "<<d.manufacturerName<<" / "<<d.version<<" / UID "<<juce::String(d.uniqueId)<<"\nDiscovery only — not a compatibility test.";auto failure=player->pluginDiscovery.failure(d);if(failure.isNotEmpty())msg<<"\nComponent blocked: "<<failure;}if(e)msg<<"\n"<<juce::String(e->detail)<<(e->favourite?" | Favourite":"");if(!player->libraryLockHeld)msg<<"\n\nAnother ORION instance owns the library.";else if(!player->libraryWritable)msg<<"\n\nRead-only library: "<<player->libraryError;else if(player->pluginRecoveryPending)msg<<"\n\nAcknowledge recovery before scanning or loading.";detail.setText(msg,false);load.setButtonText(component?"Load selected":"Discover bundle");bool available=valid()&&!scanning&&!waitingLoad&&!player->scanActive&&player->libraryWritable&&player->libraryLockHeld;
    bool ready=available&&!player->pluginRecoveryPending;
    load.setEnabled(ready&&!path.empty()&&!player->library.blocked(path)&&(!component||(target&&visible[size_t(i)].isInstrument==instrument&&player->pluginDiscovery.failure(visible[size_t(i)]).isEmpty())));
    for(auto* b:{&scan,&browse,&custom,&resume})b->setEnabled(ready);
    for(auto* b:{&fav,&retry,&quarantine})b->setEnabled(ready&&!path.empty());
    cancel.setEnabled(scanning);recover.setEnabled(available&&player->pluginRecoveryPending);}
   void edit(int op){try{if(!valid()||scanning||waitingLoad||player->scanActive||!player->libraryWritable||player->pluginRecoveryPending)throw std::runtime_error("Target changed, recovery active or library busy/read-only");auto path=key();if(path.empty())return;auto old=player->library;auto& e=player->library.ensure(path);if(op==1)e.favourite=!e.favourite;else if(op==2){player->library.retry(path);auto oldCache=player->pluginDiscovery;int i=choices.getSelectedId()-1;if(i>=0&&i<int(visible.size())){player->pluginDiscovery.clearFailure(visible[size_t(i)]);try{player->saveDiscovery();}catch(...){player->pluginDiscovery=std::move(oldCache);player->library=old;throw;}}}else player->library.finish(path,orion::PluginResult::Quarantined,"Manually quarantined");try{player->persistLibrary();}catch(...){player->library=std::move(old);throw;}refresh();}catch(const std::exception& e){report(e.what());}}
   void pick(bool folder){try{checkScan();}catch(const std::exception& e){report(e.what());return;}chooser=std::make_unique<juce::FileChooser>(folder?"Approve custom VST3 scan folder":"Discover trusted VST3 bundle",juce::File(),folder?"":"*.vst3",false);auto safe=juce::Component::SafePointer<Panel>(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories|(folder?0:juce::FileBrowserComponent::canSelectFiles),[safe,folder](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{safe->checkScan();if(folder){auto& cache=safe->player->pluginDiscovery;if(cache.custom.size()>=64)throw std::runtime_error("Custom folder limit reached");auto old=cache.custom;cache.custom.addIfNotAlreadyThere(f.getResult().getFullPathName());try{safe->player->saveDiscovery();}catch(...){cache.custom=old;throw;}safe->startFolders(juce::StringArray{f.getResult().getFullPathName()});}else{if(!f.getResult().hasFileExtension("vst3"))throw std::runtime_error("Choose a VST3 bundle");safe->start({f.getResult()});}}catch(const std::exception& e){safe->report(e.what());}});}
   void checkScan(){if(!player||!valid())throw std::runtime_error("Stop active work or reopen the library for the selected slot");if(scanning||waitingLoad||player->scanActive)throw std::runtime_error("A scan or plugin load is already active");if(!player->libraryLockHeld)throw std::runtime_error("Another instance owns the plugin library");if(!player->libraryWritable)throw std::runtime_error("Library is read-only: "+player->libraryError.toStdString());if(player->pluginRecoveryPending)throw std::runtime_error("Previous session interrupted; review and acknowledge recovery in this library");}
   void startFolders(juce::StringArray roots,bool resumeOnly=false){checkScan();at=failures=skipped=0;lastScanFailure.clear();paths.clear();scanning=true;player->scanActive=true;enumerationCancel=std::make_shared<std::atomic<bool>>(false);auto token=enumerationCancel;auto safe=juce::Component::SafePointer<Panel>(this);report("Finding VST3 bundles — Cancel is available");describe();if(!juce::Thread::launch([safe,roots,token,resumeOnly]{std::vector<juce::File> files;juce::String error;try{files=orion::discoverBundlePaths(roots,token);}catch(const std::exception& e){error=juce::String(e.what());}juce::MessageManager::callAsync([safe,token,files=std::move(files),error,resumeOnly]()mutable{if(!safe||!safe->player||safe->enumerationCancel!=token||!safe->scanning)return;safe->scanning=false;safe->player->scanActive=false;safe->enumerationCancel.reset();if(error.isNotEmpty()){safe->report(error);safe->describe();return;}try{if(resumeOnly){auto& cache=safe->player->pluginDiscovery;files.erase(std::remove_if(files.begin(),files.end(),[&](const auto& file){return safe->player->library.blocked(file.getFullPathName().toStdString())||std::any_of(cache.components.begin(),cache.components.end(),[&](const auto& component){return component.fileOrIdentifier==file.getFullPathName();});}),files.end());}safe->start(std::move(files));}catch(const std::exception& e){safe->report(e.what());safe->describe();}}); })){scanning=false;player->scanActive=false;enumerationCancel.reset();describe();throw std::runtime_error("Cannot start folder enumeration");}}
   void start(std::vector<juce::File> files){checkScan();if(files.empty()){report("No eligible VST3 bundles found (cached or quarantined bundles may have been skipped).");describe();return;}paths=std::move(files);staged=player->pluginDiscovery;at=failures=skipped=0;lastScanFailure.clear();scanning=true;player->scanActive=true;describe();startTimer(30);}
   void failScanBundle(const juce::File& file,const juce::String& reason,orion::PluginResult classification=orion::PluginResult::Failed){++failures;lastScanFailure=file.getFileName()+": "+reason;player->finishLibraryLoad(libraryKey(file),classification,reason);report(lastScanFailure);}
   void cancelWorker(){if(!worker)return;auto file=worker->bundle;bool stopped=worker->cancel();worker.reset();if(player)failScanBundle(file,stopped?"Interrupted by user or studio state change; explicit retry required.":"Scanner termination unconfirmed; explicit retry required.",orion::PluginResult::Quarantined);}
   void timerCallback()override{
    if(waitingLoad){if(!player){stopTimer();return;}if(player->loadingPlugin)return;waitingLoad=false;stopTimer();report(player->info.getText());if(player->clipRevision==sessionRevision&&player->selectedSlot()==target)revision=player->pluginRevision;refresh();return;}
    if(!valid()){finish(false,"Scan stopped: studio state or target changed.");return;}
    if(worker){
     auto file=worker->bundle;
     if(worker->running()){
      if(!worker->timedOut())return;bool stopped=worker->cancel();worker.reset();failScanBundle(file,stopped?"Isolated scanner timed out after 60 seconds.":"Scanner timed out; termination unconfirmed.",orion::PluginResult::Quarantined);if(!stopped||!player->libraryWritable)finish(false,"Scan stopped: scanner termination or journal write failed.");return;
     }
     std::vector<juce::PluginDescription> found;
     try{found=worker->result();}catch(const std::exception& e){worker.reset();failScanBundle(file,juce::String(e.what()));if(!player->libraryWritable)finish(false,"Scan stopped: "+player->libraryError);return;}
     worker.reset();
     try{player->acceptScannedBundle(file,found,staged,scanPrior);if(!player->libraryWritable)throw std::runtime_error(player->libraryError.toStdString());}
     catch(const std::exception& e){failScanBundle(file,juce::String(e.what()));finish(false,"Scan stopped: discovery checkpoint or journal could not be saved.");}
     return;
    }
    if(at>=paths.size()){finish(true);return;}auto file=paths[at++];auto key=libraryKey(file);if(player->library.blocked(key)){++skipped;return;}
    report("Scanning "+juce::String(int(at))+"/"+juce::String(int(paths.size()))+" in separate process — "+file.getFileName());
    auto* entry=player->library.find(key);scanPrior=entry?entry->result:orion::PluginResult::Unknown;
    try{player->beginLibraryLoad(key,false);}catch(const std::exception& e){++failures;lastScanFailure=file.getFileName()+": "+juce::String(e.what());finish(false,"Scan stopped: cannot create pending journal.");return;}
    try{worker=std::make_unique<orion::BundleScanner>(file);}catch(const std::exception& e){failScanBundle(file,juce::String(e.what()),scanPrior);finish(false,"Scan stopped: cannot launch worker.");}
   }
   void finish(bool keep,juce::String reason={}){if(!scanning)return;stopTimer();cancelWorker();const bool enumerating=bool(enumerationCancel);if(enumerationCancel){enumerationCancel->store(true);enumerationCancel.reset();}scanning=false;if(player){player->scanActive=false;if(keep){report(scanSummary("Discovery finished."));}else if(enumerating)report(reason.isEmpty()?"Folder search cancelled; no bundles probed in this pass.":reason);else report(scanSummary(reason.isEmpty()?"Scan cancelled; completed checkpoints and journal failures retained.":reason));}refresh();}
   juce::String scanSummary(juce::String heading)const{heading<<"\n"<<juce::String(int(at-failures-skipped))<<" processed, "<<juce::String(int(failures))<<" failed, "<<juce::String(int(skipped))<<" quarantined / skipped, "<<juce::String(int(paths.size()-at))<<" not attempted.";if(lastScanFailure.isNotEmpty())heading<<"\nLast failure: "<<lastScanFailure;return heading;}
   void resized()override{auto r=getLocalBounds().reduced(10);targetLabel.setBounds(r.removeFromTop(30));auto a=r.removeFromTop(34);search.setBounds(a.removeFromLeft(a.getWidth()*2/3).reduced(2));filter.setBounds(a.reduced(2));choices.setBounds(r.removeFromTop(36).reduced(2));auto row=[&](std::initializer_list<juce::TextButton*> b){auto a=r.removeFromTop(36);int n=int(b.size());for(auto* x:b)x->setBounds(a.removeFromLeft(a.getWidth()/n--).reduced(2));};row({&scan,&resume,&custom,&browse,&cancel});row({&load,&fav,&retry,&quarantine});row({&recover});status.setBounds(r.removeFromBottom(100).reduced(2));detail.setBounds(r.reduced(2));}
  };
  auto panel=new Panel(safe,revision,sessionRevision,target,selectedLayer()>=0);juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel);o.dialogTitle="ORION / VST3 component library";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void installPlugin(const juce::File& file,const juce::PluginDescription& wanted){
  auto* target=selectedSlot();const bool isSynth=selectedLayer()>=0;if(!target||!loaded||recallBlocked()||saveHold()||transitionPrompt||scanActive||vinylPending||!updateIdle()){setInfo("Open a session and finish active studio work before loading a plugin.");return;}
  if(target->deferred){setInfo("Deferred plugin state preserved. Save a rack and reopen normally, or explicitly unload the placeholder before replacing it.");return;}
  if(!file.getFileName().endsWithIgnoreCase(".vst3")){setInfo("Select a trusted .vst3 file or bundle.");return;}
  if(!file.exists()){setInfo("VST3 file missing.");return;}
  juce::PluginDescription desc;try{desc=orion::cachedInstallDescription(pluginDiscovery,file,wanted,isSynth);}catch(const std::exception& e){setInfo(juce::String(e.what()));return;}
  auto key=libraryKey(file);auto* entry=library.find(key);auto prior=entry?entry->result:orion::PluginResult::Unknown;try{beginLibraryLoad(key);}catch(const std::exception& e){setInfo(juce::String(e.what()));return;}
  try{const juce::ScopedLock l(lock);resetLocked();}catch(const std::exception& e){finishLibraryLoad(key,prior,"Studio reset failed before plugin creation");setInfo("Studio reset failed; plugin not loaded: "+juce::String(e.what()));return;}catch(...){finishLibraryLoad(key,prior,"Studio reset failed before plugin creation");setInfo("Studio reset failed; plugin not loaded.");return;}
  identifyLibraryPlugin(key,desc);
  double rate;int block;uint64_t deviceGeneration;{const juce::ScopedLock l(lock);rate=sampleRate;block=maxBlock;deviceGeneration=recordDeviceGeneration.load();}const auto sessionRevision=clipRevision,slotRevision=pluginRevision;loadingPlugin=true;refreshMixer();
  auto safe=juce::Component::SafePointer<Player>(this);
  try{formats.createPluginInstanceAsync(desc,rate,block,[safe,target,isSynth,desc,key,prior,deviceGeneration,sessionRevision,slotRevision](std::unique_ptr<juce::AudioPluginInstance> instance,const juce::String& error){
   if(!safe)return;safe->loadingPlugin=false;
   try{
    const juce::ScopedLock l(safe->lock);
    if(safe->recordDeviceGeneration.load()!=deviceGeneration||safe->clipRevision!=sessionRevision||safe->pluginRevision!=slotRevision||!safe->loaded||safe->recallBlocked()||safe->saveHold()||safe->transitionPrompt||safe->scanActive||safe->vinylPending||!safe->updateIdle()){safe->finishLibraryLoad(key,prior,"Studio state changed; installation cancelled without marking component failed");safe->setInfo("Studio or audio device changed while loading; retry when idle.");safe->refreshMixer();return;}
    if(!instance)throw std::runtime_error("VST3 load failed: "+error.toStdString());
    juce::PluginDescription actual;instance->fillInPluginDescription(actual);
    if(!orion::installedComponentMatches(desc,actual))throw std::runtime_error("Loaded component identity or version differs; rescan the bundle");
    if(!safe->configurePlugin(*instance,isSynth))throw std::runtime_error("Unsupported plugin bus layout");
    Slot replacement;replacement.description=desc;replacement.instance=std::move(instance);replacement.ready=true;safe->editorWindow.reset();Slot old=std::move(*target);*target=std::move(replacement);
    try{safe->rebuildLocked();}catch(...){auto failed=std::move(*target);*target=std::move(old);try{safe->rebuildLocked();}catch(...){safe->transport=false;}if(failed.instance)failed.instance->releaseResources();throw;}
    ++safe->pluginRevision;if(old.instance){try{old.instance->releaseResources();}catch(...){/* Replacement already committed; old processor is discarded. */}}
   }catch(const std::exception& e){safe->failComponent(key,desc,prior,juce::String(e.what()));safe->setInfo("Plugin load failed; previous slot retained: "+juce::String(e.what()));safe->refreshMixer();return;}
   catch(...){safe->failComponent(key,desc,prior,"Unknown processor exception");safe->setInfo("Plugin load failed; previous slot retained.");safe->refreshMixer();return;}
   safe->finishLibraryLoad(key,orion::PluginResult::Ready,"Loaded and prepared successfully");safe->refreshMixer();safe->setInfo(safe->libraryWritable?"Plugin installed in its requested slot.":"Plugin installed, but recovery journal update failed: "+safe->libraryError);
  });}catch(const std::exception& e){loadingPlugin=false;failComponent(key,desc,prior,juce::String(e.what()));setInfo("Plugin instantiation failed; previous slot retained: "+juce::String(e.what()));refreshMixer();}
  catch(...){loadingPlugin=false;failComponent(key,desc,prior,"Unknown instantiation exception");setInfo("Plugin instantiation failed; previous slot retained.");refreshMixer();}
 }
 void removePlugin(){
  auto* sl=selectedSlot();if(!sl||!loaded||recallBlocked()||saveHold()||transitionPrompt||scanActive||vinylPending||!updateIdle()){setInfo("Stop playback, recording, review, scanning and saving before unloading a plugin.");return;}
  if(sl->deferred){setInfo("Preserved plugin cannot be unloaded here. Use Plugin inventory to discard explicitly.");return;}if(!sl->instance)return;
  editorWindow.reset();Slot old;bool restored=true;
  try{
   const juce::ScopedLock l(lock);resetLocked();old=std::move(*sl);*sl=Slot{};
   try{rebuildLocked();}catch(...){*sl=std::move(old);try{rebuildLocked();}catch(...){transport=false;restored=false;}throw;}
   ++pluginRevision;
  }catch(const std::exception& e){setInfo(restored?"Unload failed; previous slot retained: "+juce::String(e.what()):"Unload failed; slot retained but graph recovery failed. Reopen session.");refreshMixer();return;}
  catch(...){setInfo(restored?"Unload failed; previous slot retained.":"Unload failed; slot retained but graph recovery failed. Reopen session.");refreshMixer();return;}
  bool releaseFailed=false;if(old.instance){try{old.instance->releaseResources();}catch(...){releaseFailed=true;}}
  refreshMixer();setInfo(releaseFailed?"Plugin unloaded; processor cleanup reported an error.":"Plugin unloaded.");
 }
 void processSlot(Slot& sl,juce::AudioBuffer<float>& work,orion::MidiTimeline* timeline,int n,const orion::Sidechain* route=nullptr,bool liveInput=false){if(!sl.ready||!sl.instance)return;
  if(!timeline&&!insertUnchanged(sl)){renderFault=true;work.clear();return;}
  if(timeline&&(!sl.plannedBuses.matches(pluginBuses(*sl.instance),true)||sl.instance->getTotalNumInputChannels()!=0||sl.instance->getTotalNumOutputChannels()!=work.getNumChannels())){renderFault=true;work.clear();return;}
  bool audition=!timeline&&work.getNumChannels()==2&&sl.audition.enabled;
  bool blend=!timeline&&work.getNumChannels()==2&&sl.wet<1.f;
  if(audition||blend){if(slotLatency(sl)!=sl.audition.latency){renderFault=true;work.clear();return;}for(int c=0;c<2;c++)auditionScratch.copyFrom(c,0,work,c,0,n);sl.audition.reference.process(auditionScratch.getWritePointer(0),auditionScratch.getWritePointer(1),n);if(audition&&sl.audition.bypass){for(int c=0;c<2;c++)work.copyFrom(c,0,auditionScratch,c,0,n);return;}}
  if(transport&&sl.baseline.size()==sl.automation.size()){double step=std::min(double(session.bars*16),automationFrame*session.bpm/(sampleRate*15.0));const auto& params=sl.instance->getParameters();for(size_t i=0;i<sl.automation.size();i++){auto& lane=sl.automation[i];if(lane.index>=0&&lane.index<params.size()&&step>=lane.points.front().step){auto* p=params[lane.index];float v=orion::automationAt(lane.points,step,sl.baseline[i]);if(std::abs(p->getValue()-v)>0.00001f)p->setValue(v);}}}
  midiBuffer.clear();if(timeline&&transport)timeline->block(n,[&](const orion::MidiEvent& e,int sample){const uint8_t bytes[3]={e.status,e.data1,e.data2};midiBuffer.addEvent(bytes,3,sample);});if(liveInput)midiBuffer.addEvents(liveMidi,0,n,0);int keyChannels=sl.instance->getTotalNumInputChannels()-2;
  if(!timeline&&work.getNumChannels()==2&&keyChannels>0&&keyChannels<=2){
   effectBus.clear(0,n);float* ptr[4]={effectBus.getWritePointer(0),effectBus.getWritePointer(1),effectBus.getWritePointer(2),effectBus.getWritePointer(3)};
   std::copy_n(work.getReadPointer(0),n,ptr[0]);std::copy_n(work.getReadPointer(1),n,ptr[1]);
   if(route&&route->source>=0&&route->source<int(session.tracks.size())){const float* a=keyBus.getReadPointer(2*route->source),*b=keyBus.getReadPointer(2*route->source+1);orion::copySidechain(*route,keyChannels,a,b,ptr[2],ptr[3],n);sl.keyAlign.process(ptr[2],ptr[3],n);}
   juce::AudioBuffer<float> combined(ptr,2+keyChannels,n);sl.instance->processBlock(combined,midiBuffer);work.copyFrom(0,0,ptr[0],n);work.copyFrom(1,0,ptr[1],n);
  }else if(!timeline&&work.getNumChannels()==2&&keyChannels!=0){renderFault=true;work.clear();}
  else sl.instance->processBlock(work,midiBuffer);
  for(int ch=0;ch<work.getNumChannels();ch++){auto* p=work.getWritePointer(ch);for(int i=0;i<n;i++)if(!std::isfinite(p[i])){p[i]=0;renderFault=true;}}
  if(blend)orion::blendInsert(work.getWritePointer(0),work.getWritePointer(1),auditionScratch.getReadPointer(0),auditionScratch.getReadPointer(1),n,sl.wet);
  if(audition){sl.audition.measure(auditionScratch.getReadPointer(0),auditionScratch.getReadPointer(1),work.getReadPointer(0),work.getReadPointer(1),n);sl.audition.apply(work.getWritePointer(0),work.getWritePointer(1),n);}
 }

 std::vector<orion::ClipSpec> clipSpecs()const{std::vector<orion::ClipSpec> out;for(auto& c:audioClips)out.push_back(c.spec);return out;}
 size_t clipBytes(const std::vector<orion::AudioClip>& clips)const{size_t total=0;for(auto& c:clips)total+=c.residentBytes();return total;}
 std::unique_ptr<juce::AudioFormatReader> openWave(const juce::File& file){
  if(!file.existsAsFile()||!file.hasFileExtension("wav"))throw std::runtime_error("Missing or unsupported WAV: "+file.getFileName().toStdString());
  auto stream=file.createInputStream();if(!stream)throw std::runtime_error("Cannot open WAV");
  juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(stream.release(),true));
  if(!reader||reader->numChannels<1||reader->numChannels>2||!std::isfinite(reader->sampleRate)||reader->sampleRate<8000||reader->sampleRate>192000||reader->lengthInSamples<1||reader->lengthInSamples>reader->sampleRate*600 )throw std::runtime_error("WAV exceeds mono/stereo or 10-minute limits.");
  return reader;
 }
 std::shared_ptr<const orion::AudioData> readWave(const juce::File& file,size_t budget){
  auto reader=openWave(file);if(uint64_t(reader->lengthInSamples)>budget/(2*sizeof(float)))throw std::runtime_error("WAV exceeds remaining decoded audio memory.");
  auto data=std::make_shared<orion::AudioData>();data->rate=reader->sampleRate;size_t len=size_t(reader->lengthInSamples);data->left.resize(len);data->right.resize(len);float* pointers[]={data->left.data(),data->right.data()};juce::AudioBuffer<float> buffer(pointers,2,int(len));
  if(!reader->read(&buffer,0,int(len),0,true,true))throw std::runtime_error("WAV decoding failed");if(reader->numChannels==1)data->right=data->left;
  return data;
 }
 orion::AudioClip loadClip(const orion::ClipSpec& spec,size_t /*budget*/){
  orion::AudioClip clip;clip.spec=spec;juce::File file(juce::String::fromUTF8(spec.path.c_str()));
  auto reader=openWave(file);clip.diskRate=reader->sampleRate;clip.diskFrames=uint64_t(reader->lengthInSamples);
  clip.validateSource();return clip;
 }
 void verifyDiskClip(const orion::AudioClip& clip){auto reader=openWave(juce::File(juce::String::fromUTF8(clip.spec.path.c_str())));if(reader->sampleRate!=clip.diskRate||uint64_t(reader->lengthInSamples)!=clip.diskFrames)throw std::runtime_error("WAV format or duration changed: "+clip.spec.path);clip.validateSource();}
 void prepareReadAhead(){
  clipIndexValid=clipTrackIndex.build(audioClips.size(),[&](size_t i){return audioClips[i].spec.track;});if(!clipIndexValid)throw std::runtime_error("Invalid audio clip track index");indexedClipRevision=clipRevision;
  readAhead.clear();readAhead.resize(audioClips.size());size_t used=0;
  for(size_t i=0;i<audioClips.size();i++){auto& c=audioClips[i];if(c.resident()||(c.spec.take&&(!c.spec.active||!channels[c.spec.track].committed)))continue;
   if(++used>64)throw std::runtime_error("Maximum 64 simultaneous streamed clips; reduce active audio clips");
   auto reader=openWave(juce::File(juce::String::fromUTF8(c.spec.path.c_str())));if(reader->sampleRate!=c.diskRate||uint64_t(reader->lengthInSamples)!=c.diskFrames)throw std::runtime_error("WAV source format or duration changed");readAhead[i]=std::make_unique<WaveReadAhead>(readThread,std::move(reader),c.spec);
  }
 }
 void hydrateClip(orion::AudioClip& clip,size_t budget){
  if(clip.resident())return;
  clip.hydrate(readWave(juce::File(juce::String::fromUTF8(clip.spec.path.c_str())),budget));
 }
 void addWave(const juce::File& file){
  if(!loaded||loadingPlugin||scanActive||captureActive.load()||printing||recallBlocked())throw std::runtime_error("Open an arrangement and stop recording, printing or plugin loading first.");
  if(audioClips.size()>=orion::clipLimit)throw std::runtime_error("Maximum 128 audio clips.");auto reader=openWave(file);orion::AudioClip clip;
  clip.spec.track=chosenTrack;clip.spec.path=file.getFullPathName().toStdString();clip.diskRate=reader->sampleRate;clip.diskFrames=uint64_t(reader->lengthInSamples);clip.spec.length=std::min(clip.diskFrames/clip.diskRate,session.bars*16*15.0/session.bpm);orion::validateClip(clip.spec,int(session.tracks.size()),session.bars*16,session.bpm);clip.validateSource();
  {const juce::ScopedLock l(lock);resetLocked();audioClips.push_back(std::move(clip));++clipRevision;}
  setInfo("WAV added at step 0 on track "+juce::String(chosenTrack+1)+"; use Audio clips to edit.");
 }
 void startPassage(orion::PassageRange range){
  if(!mixEditable())throw std::runtime_error("Stop recording or plugin loading first");
  orion::validatePassage(range,session.bars*16);
  // Reconstruct MIDI, plugin automation, effects and disk playback from the beginning.
  // External MIDI is not scheduled: this is a local monitoring operation.
  if(!startLocked(false))throw std::runtime_error("Passage playback could not start");
  try{passage.prepare(range,session.bars*16,session.bpm,sampleRate,latencyPlan.total());}
  catch(...){resetLocked();throw;}
  setInfo("Passage audition: muted real-time pre-roll from arrangement start; external MIDI disabled.");
 }
 void servicePassage(){
  const juce::ScopedTryLock l(lock);if(!l.isLocked()||!passage.active)return;
  if(transport)return;
  if(!passage.completed||diskFault||renderFault||latencyFault||syncLost.load()||syncNotice){passage.clear();return;}
  auto range=passage.range;passage.clear();
  if(range.repeat&&mixEditable()){try{startPassage(range);}catch(const std::exception& e){setInfo("Passage repeat stopped: "+juce::String(e.what()));}}
  else setInfo("Passage audition finished.");
 }
 void startRehearsal(){
  if(!mixEditable())throw std::runtime_error("Stop recording or plugin loading first");
  orion::validateClick(clickSettings);
  if(!startLocked(false))throw std::runtime_error("Rehearsal playback could not start");
  rehearsal=true;try{countIn.prepare(clickSettings.countInBars,sampleRate,session.bpm);if(countIn.active)transport=false;}catch(...){resetLocked();throw;}
  setInfo("Rehearsal: monitor-only count-in, then playback; external MIDI output disabled.");
 }
 void showMonitorClick(){
  auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component{
   juce::ToggleButton enabled{"Enable monitor-only metronome"};juce::Slider level;juce::ComboBox voice,bars;juce::Label description,status;juce::TextButton apply{"Apply"};std::function<void(orion::ClickSettings)> commit;
   Panel(orion::ClickSettings c,std::function<void(orion::ClickSettings)> fn):commit(std::move(fn)){
    for(auto* v:std::array<juce::Component*,7>{&enabled,&level,&voice,&bars,&description,&status,&apply})addAndMakeVisible(*v);
    enabled.setToggleState(c.enabled,juce::dontSendNotification);level.setRange(0,.25,.005);level.setValue(c.level,juce::dontSendNotification);level.setSliderStyle(juce::Slider::LinearHorizontal);level.setTextBoxStyle(juce::Slider::TextBoxRight,false,90,25);
    voice.addItem("Electronic",1);voice.addItem("Woodblock-style",2);voice.addItem("Mechanical-style",3);voice.setSelectedId(c.voice+1);for(int i=0;i<=4;i++)bars.addItem(i==0?juce::String("No count-in"):juce::String(i)+" bar count-in",i+1);bars.setSelectedId(c.countInBars+1);
    description.setText("Count-in applies to Rehearse. The click is added only to monitoring, not recorded WAVs.",juce::dontSendNotification);
    apply.onClick=[this]{try{commit({enabled.getToggleState(),float(level.getValue()),voice.getSelectedId()-1,bars.getSelectedId()-1});status.setText("Monitor click updated. Not stored in project files.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};setSize(720,240);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);enabled.setBounds(r.removeFromTop(34));level.setBounds(r.removeFromTop(36));auto row=r.removeFromTop(36);voice.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));bars.setBounds(row.reduced(2));description.setBounds(r.removeFromTop(40));apply.setBounds(r.removeFromTop(36).removeFromLeft(130));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>(clickSettings,[safe](orion::ClickSettings c){if(!safe)throw std::runtime_error("Studio closed");orion::validateClick(c);const juce::ScopedLock l(safe->lock);if(safe->transport||safe->countIn.active||safe->printing||safe->captureActive.load())throw std::runtime_error("Stop playback and recording before changing click settings");safe->clickSettings=c;});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION monitor metronome";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showAudioTimeline(){
  if(!mixEditable()){setInfo("Open an arrangement and stop recording or loading first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=std::make_shared<uint64_t>(clipRevision);
  std::vector<bool> committed;for(size_t i=0;i<session.tracks.size();i++)committed.push_back(channels[i].committed);
  auto history=std::make_shared<orion::TimelineHistory<std::vector<orion::AudioClip>>>();auto markerRev=std::make_shared<uint64_t>(markerRevision);
  std::map<std::string,double> sourceDurations;for(const auto& c:audioClips){double rate=c.audio?c.audio->rate:c.diskRate;uint64_t frames=c.audio?c.audio->left.size():c.diskFrames;if(rate>0&&frames)sourceDurations[c.spec.path]=frames/rate;}
  auto panel=std::make_unique<AudioTimelinePanel>(clipSpecs(),trackNames,committed,session.bars,session.bpm,std::move(sourceDurations),[safe,revision,history](size_t index,orion::TimelineEdit mode,int step,orion::TimelineFades fades){
   if(!safe||!safe->mixEditable()||safe->clipRevision!=*revision )throw std::runtime_error("Session changed or recording active; reopen timeline");
   const juce::ScopedLock l(safe->lock);if(safe->transport||safe->countIn.active||safe->reviewPlaying||safe->saveHold())throw std::runtime_error("Stop playback, review or saving before editing");
   std::vector<orion::AudioClip> next;auto stagedHistory=*history;
   if(mode==orion::TimelineEdit::Undo||mode==orion::TimelineEdit::Redo){next=stagedHistory.restore(safe->audioClips,mode==orion::TimelineEdit::Undo);}
   else if(mode==orion::TimelineEdit::Crossfade){
    auto pair=orion::timelineCrossfade(safe->clipSpecs(),index,step,int(safe->session.tracks.size()),safe->session.bars*16,safe->session.bpm);
    next=safe->audioClips;next[pair.left].spec=pair.first;next[pair.right].spec=pair.second;
    next[pair.left].validateSource();next[pair.right].validateSource();if(orion::sameTimelineEdit(safe->audioClips[pair.left].spec,pair.first)&&orion::sameTimelineEdit(safe->audioClips[pair.right].spec,pair.second))throw std::runtime_error("No audio edit needed; crossfade already applied");stagedHistory.record(safe->audioClips);
   }else{
    if(index>=safe->audioClips.size())throw std::runtime_error("Select an audio clip");
    auto original=safe->audioClips[index];if(mode!=orion::TimelineEdit::Remove)original.validateSource();double rate=original.audio?original.audio->rate:original.diskRate;uint64_t frames=original.audio?original.audio->left.size():original.diskFrames;
    auto specs=mode==orion::TimelineEdit::SetFades?std::vector<orion::ClipSpec>{orion::setTimelineFades(original.spec,fades,int(safe->session.tracks.size()),safe->session.bars*16,safe->session.bpm)}:orion::editTimelineClip(original.spec,mode,step,int(safe->session.tracks.size()),safe->session.bars*16,safe->session.bpm,rate>0?frames/rate:-1.);
    if(specs.size()==1&&orion::sameTimelineEdit(original.spec,specs.front()))throw std::runtime_error("No audio edit needed; values unchanged");
    if(safe->audioClips.size()-1+specs.size()>orion::clipLimit)throw std::runtime_error("Maximum 128 clips");
    next=safe->audioClips;
    if(specs.empty())next.erase(next.begin()+index);
    else{next[index].spec=specs[0];next[index].validateSource();if(specs.size()==2){auto right=original;right.spec=specs[1];right.validateSource();next.push_back(std::move(right));}}
    stagedHistory.record(safe->audioClips);
   }
   orion::commitTimelineEdit(safe->audioClips,*history,std::move(next),std::move(stagedHistory),[&](const auto& candidate){
    if(candidate.size()>orion::clipLimit)throw std::runtime_error("Maximum 128 clips");
    for(const auto& clip:candidate){
     orion::validateClip(clip.spec,int(safe->session.tracks.size()),safe->session.bars*16,safe->session.bpm);clip.validateSource();
     // Recheck newly introduced or edited source references, including undo/redo.
     if(!clip.resident()&&!clip.spec.take&&std::none_of(safe->audioClips.begin(),safe->audioClips.end(),[&](const auto& old){return old.spec.path==clip.spec.path&&orion::sameTimelineEdit(old.spec,clip.spec);}))safe->verifyDiskClip(clip);
    }
   },[&]{safe->resetLocked();});*revision=++safe->clipRevision;return safe->clipSpecs();
  },[safe,revision]()->std::pair<bool,double>{if(!safe||safe->clipRevision!=*revision)return {false,-1};const juce::ScopedTryLock l(safe->lock);if(!l.isLocked())return {true,-2};if(safe->captureActive.load()||safe->printing||safe->reviewPlaying||safe->countIn.active||safe->loadingPlugin||safe->scanActive||safe->saveHold())return {true,-2};return {true,safe->transport?std::max(0.,double(safe->automationFrame)-safe->latencyPlan.total())*safe->session.bpm/(safe->sampleRate*15.): -1};},[safe,revision](int action,int start,int end,bool repeat){if(!safe||safe->clipRevision!=*revision)throw std::runtime_error("Session changed; reopen timeline");const juce::ScopedLock l(safe->lock);if(!safe->mixEditable())throw std::runtime_error("Stop recording or loading first");if(action==0)safe->resetLocked();else safe->startPassage({start,end,repeat});},markers,[safe,revision,markerRev](int step,std::string name,bool remove){if(!safe||safe->clipRevision!=*revision||safe->markerRevision!=*markerRev||!safe->mixEditable())throw std::runtime_error("Session or markers changed; reopen timeline");orion::updateMarker(safe->markers,step,std::move(name),remove,safe->session.bars*16);*markerRev=++safe->markerRevision;return safe->markers;},[safe,revision](size_t index,int op){if(!safe||!safe->mixEditable()||safe->clipRevision!=*revision||index>=safe->audioClips.size())throw std::runtime_error("Session changed; reopen timeline");auto& c=safe->audioClips[index].spec;if(!c.take)throw std::runtime_error("Select a performance take");{const juce::ScopedLock l(safe->lock);if(safe->transport||safe->countIn.active||safe->reviewPlaying)throw std::runtime_error("Stop playback before opening take tools");}safe->chosenTrack=c.track;safe->trackChoice.setSelectedId(c.track+1,juce::dontSendNotification);safe->refreshMixer();if(op==0)safe->showTakes();else if(op==1)safe->showGraphicalComp();else if(op==2)safe->showBatchReview();else throw std::runtime_error("Unknown take tool");});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION multitrack audio timeline";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showClipPanel(){
  if(!mixEditable()||saveHold()){setInfo("Open an editable arrangement and stop active work first.");return;}auto safe=juce::Component::SafePointer<Player>(this);auto revision=std::make_shared<uint64_t>(clipRevision);
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(new ClipPanel(clipSpecs(),int(session.tracks.size()),[safe,revision](int i,const orion::ClipSpec* spec,bool erase){
   if(!safe||safe->clipRevision!=*revision)throw std::runtime_error("Arrangement changed; reopen Audio clips.");if(!safe->mixEditable()||safe->saveHold())throw std::runtime_error("Stop recording, plugin work or saving first.");if(i<0||i>=int(safe->audioClips.size()))throw std::runtime_error("Clip unavailable");
   const juce::ScopedLock l(safe->lock);if(safe->transport||safe->countIn.active||safe->reviewPlaying)throw std::runtime_error("Stop playback or review before editing");if(!erase){if(!spec)throw std::runtime_error("Missing clip edits");auto copy=safe->audioClips[size_t(i)];if(copy.spec.take&&!copy.spec.batch.empty())throw std::runtime_error("Use Takes / comp for grouped recordings; clip edits are disabled for synchronized takes.");if(copy.spec.take&&spec->track!=copy.spec.track)throw std::runtime_error("A performance take belongs to its source track.");copy.spec=*spec;orion::validateClip(copy.spec,int(safe->session.tracks.size()),safe->session.bars*16,safe->session.bpm);copy.validateSource();if(!copy.resident())safe->verifyDiskClip(copy);safe->resetLocked();safe->audioClips[size_t(i)]=std::move(copy);}else{auto removed=safe->audioClips[size_t(i)].spec;if(removed.take&&!removed.batch.empty())throw std::runtime_error("Grouped takes cannot be removed individually.");auto next=safe->audioClips;next.erase(next.begin()+i);safe->resetLocked();safe->audioClips.swap(next);if(removed.take&&removed.active){auto previous=safe->channels[removed.track].committed;safe->channels[removed.track].committed=false;try{safe->rebuildLocked();}catch(...){safe->audioClips.swap(next);safe->channels[removed.track].committed=previous;try{safe->rebuildLocked();}catch(...){safe->deviceGraphFault=true;}throw;}safe->refreshMixer();}}*revision=++safe->clipRevision;return safe->clipSpecs();}));
  o.dialogTitle="ORION audio clip editor";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 orion::Rack captureRack(bool includePluginState=true){
  if(recallBlocked())throw std::runtime_error("Incomplete project recall; reopen a project before capturing or saving a rack");
  if(loadingPlugin||captureActive.load()||printing||!loaded)throw std::runtime_error("Finish recording/printing or plugin loading and open a session first.");
  orion::Rack rack;
  {const juce::ScopedLock l(lock);if(includePluginState)resetLocked();rack.session=session;rack.master=masterGain;rack.clips=clipSpecs();rack.ensemble=ensembleSeed;rack.mastering=mastering;rack.room=room;rack.tape=tape;rack.log=sessionLog;rack.hardware=hardware;rack.mixes=namedMixes;rack.markers=markers;rack.profile=studioProfile;rack.tapeSheet=tapeSheet;if(historyCurrent())rack.generationHistory=generationHistory;if(generationSwitch&&generationSwitch->revision==clipRevision&&orion::sameGenerationPlayback(generationPlayback(),generationSwitch->reducedOn?generationSwitch->reduced:generationSwitch->original))rack.generation=orion::GenerationPair{generationSwitch->original,generationSwitch->reduced,generationSwitch->reducedOn,generationSwitch->name,generationSwitch->date};for(int g=0;g<4;g++)rack.groups[g]=groups[g].settings;
   auto captureSlot=[&](Slot& sl,int t,int i){if(sl.deferred){auto saved=*sl.deferred;saved.track=t;saved.slot=i;rack.plugins.push_back(std::move(saved));return;}if(!sl.instance)return;juce::MemoryBlock state;if(includePluginState)sl.instance->getStateInformation(state);if(state.getSize()>6*1024*1024)throw std::runtime_error("Plugin state exceeds 6 MiB");auto xml=sl.description.createXml();if(!xml)throw std::runtime_error("Missing plugin description");rack.plugins.push_back({t,i,xml->toString().toStdString(),state.toBase64Encoding().toStdString(),sl.automation,sl.comparison,sl.wet});};
   for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];rack.channels.push_back({i<trackIds.size()?trackIds[i]:"",i<trackNames.size()?trackNames[i]:"",c.mix.gain,c.mix.pan,c.mix.send,c.mix.mute,c.mix.solo,c.automation,c.committed,c.layers,c.outputs,c.performer,c.sidechains,c.group,c.bleed,c.placement,c.microphones,c.calibration,c.midiChannel});captureSlot(c.synth,int(i),0);captureSlot(c.fx[0],int(i),1);captureSlot(c.fx[1],int(i),2);for(int k=0;k<4;k++)captureSlot(c.rec[k],int(i),k+3);for(int k=0;k<3;k++)captureSlot(c.extraSynth[k],int(i),k+7);}
   for(int i=0;i<2;i++)captureSlot(masterFx[i],-1,i+1);for(int g=0;g<4;g++)for(int i=0;i<2;i++)captureSlot(groups[g].fx[i],-2-g,i+1);}
  return rack;
 }
 void saveRack(const juce::File& file){
  if(file.exists())throw std::runtime_error("Choose a new rack filename; existing files are not overwritten.");
  auto data=orion::writeRack(captureRack());
  if(!file.replaceWithData(data.data(),data.size()))throw std::runtime_error("Unable to write rack");
  setInfo("Native rack saved: "+file.getFileName()+" · save editable composition JSON separately.");
 }
 void restoreRack(const juce::File& file,bool safeOpen=false){
  if(loadingPlugin||captureActive.load()||printing)throw std::runtime_error("Stop recording, printing or plugin loading first.");
  if(file.getSize()<1||uint64_t(file.getSize())>orion::rackMaxBytes)throw std::runtime_error("Invalid rack file size.");
  juce::MemoryBlock bytes;if(!file.loadFileAsData(bytes))throw std::runtime_error("Unable to read rack");
  restoreRackData(orion::readRack(std::string(static_cast<const char*>(bytes.getData()),bytes.getSize())),safeOpen);setProjectRecordingDirectory({});
 }
 void restoreRackData(orion::Rack rack,bool safeOpen=false,bool requireAllPlugins=false,bool* mutationStarted=nullptr){
  if(mutationStarted)*mutationStarted=false;
  if(loadingPlugin||captureActive.load()||printing)throw std::runtime_error("Stop recording, printing or plugin loading first.");
  orion::validateRack(rack);
  std::vector<orion::AudioClip> restoredClips;size_t used=0;for(auto& spec:rack.clips){if(!juce::File::isAbsolutePath(juce::String::fromUTF8(spec.path.c_str())))throw std::runtime_error("Clip path must be absolute");auto clip=loadClip(spec,orion::clipMemoryLimit-used);used+=clip.residentBytes();restoredClips.push_back(std::move(clip));}
  std::array<Channel,16> replacement;std::array<Slot,2> replacementMaster;std::array<Group,4> replacementGroups;for(int g=0;g<4;g++)replacementGroups[g].settings=rack.groups[g];
  std::vector<std::string> ids,names;for(size_t i=0;i<rack.channels.size();i++){auto& a=rack.channels[i];auto& m=replacement[i].mix;m.gain=a.gain;m.pan=a.pan;m.send=a.send;m.mute=a.mute;m.solo=a.solo;replacement[i].automation=a.automation;replacement[i].committed=a.committed;replacement[i].layers=a.layers;replacement[i].outputs=a.outputs;replacement[i].performer=a.performer;replacement[i].sidechains=a.sidechains;replacement[i].group=a.group;replacement[i].bleed=a.bleed;replacement[i].placement=a.placement;replacement[i].microphones=a.microphones;replacement[i].calibration=a.calibration;replacement[i].midiChannel=a.midiChannel;ids.push_back(a.id);names.push_back(a.name);}if(ids.front().empty())ids.clear();
  // Validate all descriptors before loading any native code. Opening a trusted rack is an explicit user action.
  std::vector<juce::PluginDescription> descs;
  for(auto& p:rack.plugins){auto xml=juce::parseXML(juce::String::fromUTF8(p.description.data(),int(p.description.size())));juce::PluginDescription d;
   if(!xml||!d.loadFromXml(*xml)||d.pluginFormatName!="VST3"||d.isInstrument!=(p.track>=0&&(p.slot==0||p.slot>=7)))throw std::runtime_error("Invalid VST3 description");
   if(!juce::File::isAbsolutePath(d.fileOrIdentifier))throw std::runtime_error("Plugin path must be absolute");juce::File pluginFile(d.fileOrIdentifier);if(!pluginFile.getFileName().endsWithIgnoreCase(".vst3"))throw std::runtime_error("Invalid VST3 path");descs.push_back(d);}
  double rate;int block;uint64_t deviceGeneration;{const juce::ScopedLock l(lock);resetLocked();rate=sampleRate;block=maxBlock;deviceGeneration=recordDeviceGeneration.load();}
  // Stage all plugins before replacing the current rack. A failed restore leaves the previous rack loaded, but stopped.
  for(size_t i=0;i<rack.plugins.size();i++){auto& p=rack.plugins[i];auto& d=descs[i];Slot* target=p.track< -1?&replacementGroups[size_t(-2-p.track)].fx[size_t(p.slot-1)]:p.track==-1?&replacementMaster[size_t(p.slot-1)]:(p.slot==0?&replacement[size_t(p.track)].synth:(p.slot<=2?&replacement[size_t(p.track)].fx[size_t(p.slot-1)]:(p.slot<=6?&replacement[size_t(p.track)].rec[size_t(p.slot-3)]:&replacement[size_t(p.track)].extraSynth[size_t(p.slot-7)])));
   auto key=libraryKey(juce::File(d.fileOrIdentifier));
   if(orion::deferPlugin(safeOpen,juce::File(d.fileOrIdentifier).exists())||library.blocked(key)||pluginDiscovery.failure(d).isNotEmpty()||!libraryWritable||pluginRecoveryPending){if(requireAllPlugins)throw std::runtime_error("Preset not applied: unavailable plugin "+d.name.toStdString());target->description=d;target->deferred=p;target->deferReason=safeOpen?"Safe open":!juce::File(d.fileOrIdentifier).exists()?"VST3 file missing":!libraryWritable?"Library unavailable":pluginRecoveryPending?"Previous session recovery gate":"Plugin quarantined";continue;}
   auto* oldEntry=library.find(key);auto prior=oldEntry?oldEntry->result:orion::PluginResult::Unknown;beginLibraryLoad(key);identifyLibraryPlugin(key,d);try{
   juce::String error;auto instance=formats.createPluginInstance(d,rate,block,error);
   if(!instance)throw std::runtime_error("Cannot restore "+d.name.toStdString()+": "+error.toStdString());
   juce::PluginDescription actual;instance->fillInPluginDescription(actual);if(actual.isInstrument!=d.isInstrument||actual.name!=d.name||(d.uniqueId!=0&&actual.uniqueId!=d.uniqueId)||(!d.manufacturerName.isEmpty()&&actual.manufacturerName!=d.manufacturerName))throw std::runtime_error("Restored plugin identity differs: "+d.name.toStdString());
   if(orion::recallVersionDiffers(d.version.toStdString(),actual.version.toStdString())&&!requireAllPlugins){target->description=d;target->deferred=p;target->deferReason="Saved VST version "+d.version+" differs from installed "+actual.version+"; saved state retained";finishLibraryLoad(key,orion::PluginResult::Ready,"Version differs; project state deferred");continue;}
   juce::MemoryBlock state;if(!state.fromBase64Encoding(juce::String::fromUTF8(p.state.data(),int(p.state.size())))||state.getSize()>6*1024*1024)throw std::runtime_error("Invalid plugin state");
   if(!configurePlugin(*instance,p.track>=0&&(p.slot==0||p.slot>=7)))throw std::runtime_error("Unsupported plugin bus layout: "+d.name.toStdString());
   if(state.getSize())instance->setStateInformation(state.getData(),int(state.getSize()));for(auto& lane:p.automation)if(!parameterMatches(*instance,lane))throw std::runtime_error("Plugin parameter layout changed: "+d.name.toStdString());
   
   target->instance=std::move(instance);target->description=d;target->automation=p.automation;for(auto& saved:p.comparison.states)if(!saved.empty()){juce::MemoryBlock decoded;if(!decoded.fromBase64Encoding(juce::String::fromUTF8(saved.data(),int(saved.size())))||decoded.getSize()==0||decoded.getSize()>orion::pluginRawStateLimit)throw std::runtime_error("Invalid saved plugin comparison state");}target->comparison=p.comparison;target->wet=p.wet;target->ready=true;finishLibraryLoad(key,orion::PluginResult::Ready,"Rack restored and prepared");}catch(const std::exception& e){target->instance.reset();target->ready=false;target->description=d;target->deferred=p;target->deferReason=juce::String(e.what());failComponent(key,d,prior,target->deferReason);if(requireAllPlugins)throw;}}
  editorWindow.reset();
  {const juce::ScopedLock l(lock);if(rate!=sampleRate||block!=maxBlock||deviceGeneration!=recordDeviceGeneration.load())throw std::runtime_error("Audio device changed; retry rack restore.");
   resetLocked();if(mutationStarted)*mutationStarted=true;rackRestoreIncomplete=true;
   // Do not release the old processors until the replacement owns the live rack.
   ++pluginRevision;channels.swap(replacement);masterFx.swap(replacementMaster);groups.swap(replacementGroups);audioClips.swap(restoredClips);++clipRevision;session=std::move(rack.session);trackIds=std::move(ids);trackNames=std::move(names);masterGain=rack.master;mastering=rack.mastering;room=rack.room;tape=rack.tape;sessionLog=std::move(rack.log);hardware=rack.hardware;deskSettings={};deskInitialized=false;namedMixes=std::move(rack.mixes);markers=std::move(rack.markers);studioProfile=rack.profile;tapeSheet=rack.tapeSheet;generationHistory=std::move(rack.generationHistory);if(generationHistory.nodes.empty()&&rack.generation)generationHistory=orion::generationHistoryFromPair(*rack.generation);generationHistoryRevision=clipRevision;generationClipRefs=clipSpecs();generationSwitch.reset();if(rack.generation){auto& g=*rack.generation;generationSwitch=GenerationSwitch{std::move(g.original),std::move(g.reduced),clipRevision,g.reducedOn,std::move(g.name),std::move(g.date)};}workspace=orion::studioEra(studioProfile).home;++markerRevision;mixHistory.clear();mixDragging=false;ensembleSeed=rack.ensemble;loaded=true;chosenTrack=0;rebuildLocked();rackRestoreIncomplete=false;}
  auto releaseOld=[](Slot& sl){if(sl.instance&&sl.ready){sl.ready=false;try{sl.instance->releaseResources();}catch(...){}}};
  for(auto& c:replacement){releaseOld(c.synth);for(auto& x:c.extraSynth)releaseOld(x);for(auto& x:c.rec)releaseOld(x);for(auto& x:c.fx)releaseOld(x);}for(auto& g:replacementGroups)for(auto& x:g.fx)releaseOld(x);for(auto& x:replacementMaster)releaseOld(x);
  updateTracks();play.setEnabled(true);stop.setEnabled(true);setInfo("Native rack restored · "+juce::String(deferredCount())+" deferred plugins. "+(deferredCount()?juce::String("Preview only; recording blocked."):juce::String("Editable browser project remains separate.")));
 }
 static std::filesystem::path fsPath(const juce::File& file){return std::filesystem::u8path(file.getFullPathName().toStdString());}
#if ORION_EMBEDDED
 static std::pair<orion::Session,std::vector<std::string>> packageSnapshot(const juce::var& payload){
  auto* o=payload.getDynamicObject();if(!o)throw std::runtime_error("Invalid composition snapshot");
  auto text=o->getProperty("text").toString();if(text.isEmpty()||text.getNumBytesAsUTF8()>32000000)throw std::runtime_error("Invalid composition snapshot size");
  std::istringstream input(text.toStdString());auto snapshot=orion::readSession(input);std::vector<std::string> ids;
  auto list=o->getProperty("ids");auto* array=list.getArray();if(!array||array->size()!=int(snapshot.tracks.size()))throw std::runtime_error("Invalid track identities");
  for(auto& id:*array){auto value=id.toString().toStdString();if(value.empty()||value.size()>100||std::find(ids.begin(),ids.end(),value)!=ids.end())throw std::runtime_error("Invalid track identity");ids.push_back(value);}
  return {std::move(snapshot),std::move(ids)};
 }
 static std::string packageComposition(const juce::var& payload){
  auto* o=payload.getDynamicObject();if(!o)throw std::runtime_error("Invalid project message");auto json=o->getProperty("composition").toString();
  if(json.isEmpty()||json.getNumBytesAsUTF8()>orion::compositionLimit)throw std::runtime_error("Invalid composition JSON size");
  auto p=juce::JSON::parse(json);auto* root=p.getDynamicObject();if(!root||root->getProperty("schema").toString()!="orion-studio"||!root->getProperty("tracks").isArray())throw std::runtime_error("Invalid composition JSON");
  return json.toStdString();
 }
 static juce::File recoveryDirectory(){return studioProfileDirectory().getChildFile("Recovery");}
 static juce::File activeSessionFile(){return recoveryDirectory().getParentDirectory().getChildFile("Active session v1.txt");}
 void beginStartupRecovery()noexcept{
  try{
   startupMarkerLockHeld=startupSessionLock.enter(0);if(!startupMarkerLockHeld)return;
   auto file=activeSessionFile();auto parent=file.getParentDirectory();if(std::filesystem::is_symlink(fsPath(parent))||!parent.createDirectory().wasOk())throw std::runtime_error("Unsafe session marker directory");
   bool symlink=std::filesystem::is_symlink(fsPath(file));bool exists=file.exists()||symlink;bool valid=exists&&!symlink&&file.existsAsFile()&&file.getSize()<=128&&file.loadFileAsString()==orion::activeSessionMarker;
   auto state=orion::startupRecovery(true,exists,valid);
   if(state==orion::StartupRecovery::Invalid){setInfo("Unrecognized session marker preserved; automatic interruption detection disabled.");return;}
   startupRecoveryPrompt=state==orion::StartupRecovery::Interrupted;
   juce::TemporaryFile temp(file);std::string bytes=orion::activeSessionMarker;
   if(!temp.getFile().replaceWithData(bytes.data(),bytes.size())||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot write session marker");
   startupMarkerOwned=true;
  }catch(const std::exception& e){setInfo("Startup recovery detection unavailable: "+juce::String(e.what()));}
 }
 void endStartupRecovery()noexcept{
  try{if(startupMarkerOwned){auto file=activeSessionFile();if(file.existsAsFile()&&!std::filesystem::is_symlink(fsPath(file))&&file.getSize()<=128&&file.loadFileAsString()==orion::activeSessionMarker)file.deleteFile();}}catch(...){}
  if(startupMarkerLockHeld){startupSessionLock.exit();startupMarkerLockHeld=false;}
 }
 void offerStartupRecovery(){
  if(!startupRecoveryPrompt||!isShowing()||!transitionIdle()||transitionPrompt)return;
  startupRecoveryPrompt=false;transitionPrompt=true;auto safe=juce::Component::SafePointer<Player>(this);
  auto* dialog=new juce::AlertWindow("Previous studio session interrupted","ORION found an active-session marker left by an earlier run. This can also happen after a forced shutdown. Inspect available recovery checkpoints or continue without restoring. No checkpoint or saved project will be deleted.",juce::MessageBoxIconType::WarningIcon,this);
  dialog->addButton("Review recovery",1);dialog->addButton("Continue without restore",0,juce::KeyPress(juce::KeyPress::escapeKey));
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe](int result){if(!safe)return;safe->transitionPrompt=false;if(result==1)juce::MessageManager::callAsync([safe]{if(safe)try{safe->showRecoveryCheckpoints();}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});}),true);
 }
 static juce::File draftDirectory(){return recoveryDirectory().getChildFile("Composition drafts");}
 std::pair<std::string,std::string> recoveryIdentity(const std::vector<std::string>& ids)const{
  if(recoverySourceFile!=juce::File()&&!ids.empty()&&!trackIds.empty()&&ids.front()==trackIds.front()){
   auto f=recoverySourceFile;auto path=f.hasFileExtension("orion-session")?f.getParentDirectory():f;
   return {(f.hasFileExtension("orion-session")?"folder:":"package:")+path.getFullPathName().toStdString(),f.getFullPathName().toStdString()};
  }
  if(ids.empty()||ids.front().empty())throw std::runtime_error("No project identity for recovery");
  return {"draft:"+ids.front(),""};
 }
 static orion::CompositionDraft readDraftFile(const juce::File& f){
  if(!f.existsAsFile()||std::filesystem::is_symlink(fsPath(f))||f.getSize()<8||uint64_t(f.getSize())>orion::compositionLimit+2*orion::recoveryIdentityLimit+256)throw std::runtime_error("Invalid draft file");std::ifstream in(fsPath(f),std::ios::binary);return orion::readDraft(in);
 }
 void saveCompositionDraft(const std::string& json,const std::pair<std::string,std::string>& identity){
  auto signature=orion::recoverySignature(json,identity.first);if(draftSignatureKnown&&signature==lastDraftSignature)return;
  auto dir=draftDirectory();if(std::filesystem::is_symlink(fsPath(recoveryDirectory()))||std::filesystem::is_symlink(fsPath(dir))||!dir.createDirectory().wasOk())throw std::runtime_error("Cannot create draft directory");
  std::array<uint64_t,orion::recoverySlots> times{};std::array<bool,orion::recoverySlots> eligible{};std::array<juce::File,orion::recoverySlots> slots;
  for(size_t i=0;i<slots.size();++i){auto& f=slots[i];f=dir.getChildFile("Draft "+juce::String(int(i+1)).paddedLeft('0',2)+".orion-draft");try{if(std::filesystem::is_symlink(fsPath(f)))continue;if(!f.exists()){eligible[i]=true;continue;}auto old=readDraftFile(f);eligible[i]=orion::recoverySlotOwned(old.projectKey,identity.first);times[i]=uint64_t(std::max<juce::int64>(1,f.getLastModificationTime().toMilliseconds()));}catch(...){}}
  auto index=orion::chooseProtectedRecoverySlot(times,eligible);if(!index)throw std::runtime_error("Draft slots full of other projects or protected files; archive them manually");
  auto file=slots[*index];juce::TemporaryFile temp(file);orion::CompositionDraft state{json,juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString(),identity.first,identity.second};
  {std::ofstream out(fsPath(temp.getFile()),std::ios::binary|std::ios::trunc);orion::writeDraft(out,state);out.close();if(!out)throw std::runtime_error("Draft write failed");}
  auto checked=readDraftFile(temp.getFile());if(checked.composition!=state.composition||checked.projectKey!=state.projectKey||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Draft verification or finalization failed");
  lastDraftSignature=signature;draftSignatureKnown=true;
 }
 void exportRecoveryDraft(const juce::File& file){
  auto state=std::make_shared<orion::CompositionDraft>(readDraftFile(file));auto json=juce::String::fromUTF8(state->composition.data(),int(state->composition.size()));if(!juce::JSON::parse(json).isObject())throw std::runtime_error("Invalid draft composition");
  chooser=std::make_unique<juce::FileChooser>("Export composition-only recovery (no native rack)",juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("Recovered composition.orion.json"),"*.json");auto safe=juce::Component::SafePointer<Player>(this);
  chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,state](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{auto target=f.getResult().withFileExtension("json");if(target.exists())throw std::runtime_error("Choose a new filename; existing files are not replaced");juce::TemporaryFile temp(target);if(!temp.getFile().replaceWithData(state->composition.data(),state->composition.size())||!std::filesystem::copy_file(fsPath(temp.getFile()),fsPath(target),std::filesystem::copy_options::none))throw std::runtime_error("Draft export failed");safe->setInfo("Composition draft exported. Import JSON in the composer; native equipment is not included.");}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
 }
 void saveRecovery(const juce::var& payload,bool manual){
  if(transitionPrompt)return;auto now=juce::Time::getMillisecondCounterHiRes();if(!manual&&now-lastDraftAttempt<60000&&now-lastRecoveryAttempt<orion::recoveryIntervalMs)return;
  if(loadingPlugin||captureActive.load()||printing||recallBlocked()||saveHold()||scanActive){if(manual)throw std::runtime_error("Finish recording, plugin loading or project opening first.");return;}
  {const juce::ScopedTryLock l(lock);if(!l.isLocked()||transport||countIn.active||reviewPlaying){if(manual)throw std::runtime_error("Stop playback, count-in and review before making a recovery snapshot.");return;}}
  if(!checkpointLock.enter(0))throw std::runtime_error("Another ORION instance is using recovery slots");struct CheckpointGuard{juce::InterProcessLock& lock;~CheckpointGuard(){lock.exit();}} checkpointGuard{checkpointLock};
  auto snapshot=packageSnapshot(payload);auto json=packageComposition(payload);auto identity=recoveryIdentity(snapshot.second);
  if(manual||now-lastDraftAttempt>=60000){lastDraftAttempt=now;if(manual||!sessionChange.baseline||orion::recoverySignature(json,"")!=baselineCompositionSignature)try{saveCompositionDraft(json,identity);}catch(const std::exception& e){setInfo("Composition draft not saved: "+juce::String(e.what()));if(manual)throw;}}
  // A browser-only edit must not be paired with an older native arrangement.
  if(!loaded||orion::sessionText(snapshot.first)!=orion::sessionText(session)||snapshot.second!=trackIds){if(manual)bridgeStatus("Composition draft saved separately; native arrangement not synchronized.");return;}
  if(!manual&&now-lastRecoveryAttempt<orion::recoveryIntervalMs)return;lastRecoveryAttempt=now;
  auto rack=captureRack();orion::verifyCompositionSnapshot(rack,snapshot.first,snapshot.second);
  orion::forEachAsset(rack,[&](const std::string& ref){auto path=juce::String::fromUTF8(ref.c_str());if(!juce::File::isAbsolutePath(path)||!juce::File(path).existsAsFile())throw std::runtime_error("Recovery audio source unavailable");});
  if(sessionChange.baseline){sessionChange.composition(orion::recoverySignature(json,"")!=baselineCompositionSignature);sessionChange.native(structuralSignature(rack));sessionChange.verify(fullSignature(rack));changeCheckedAt=juce::Time::getCurrentTime().formatted("%H:%M:%S");}auto signature=orion::recoverySignature(identity.first, std::to_string(orion::recoverySignature(json,orion::writeRack(rack))));if(!manual&&recoverySignatureKnown&&signature==lastRecoverySignature)return;
  auto dir=recoveryDirectory();if(std::filesystem::is_symlink(fsPath(dir))||!dir.createDirectory().wasOk())throw std::runtime_error("Cannot create recovery directory");
  std::array<uint64_t,orion::recoverySlots> times{};std::array<bool,orion::recoverySlots> eligible{};std::array<juce::File,orion::recoverySlots> slots;size_t protectedSlots=0;
  for(size_t i=0;i<slots.size();i++){slots[i]=dir.getChildFile("Recovery "+juce::String(int(i+1)).paddedLeft('0',2)+".orion-recovery");try{
   if(std::filesystem::is_symlink(fsPath(slots[i])))throw std::runtime_error("Unsafe slot");
   if(!slots[i].exists()){eligible[i]=true;continue;}
   if(!slots[i].existsAsFile()||slots[i].getSize()<8||uint64_t(slots[i].getSize())>orion::recoveryFileLimit)throw std::runtime_error("Invalid slot size");
   std::ifstream in(fsPath(slots[i]),std::ios::binary);auto old=orion::readRecovery(in);eligible[i]=orion::recoverySlotOwned(old.projectKey,identity.first);if(!eligible[i])++protectedSlots;
   times[i]=uint64_t(std::max<juce::int64>(1,slots[i].getLastModificationTime().toMilliseconds()));
  }catch(...){++protectedSlots;}}
  auto selected=orion::chooseProtectedRecoverySlot(times,eligible);if(!selected)throw std::runtime_error("All recovery slots protected; inspect checkpoints and archive damaged files manually");
  auto file=slots[*selected];juce::TemporaryFile temp(file);
  orion::RecoveryManifest state{std::move(json),std::move(rack),juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString(),identity.first,identity.second};
  {std::ofstream out(fsPath(temp.getFile()),std::ios::binary|std::ios::trunc);orion::writeRecovery(out,state);out.close();if(!out)throw std::runtime_error("Cannot write recovery snapshot");}
  {std::ifstream in(fsPath(temp.getFile()),std::ios::binary);orion::verifyRecoveryReadback(in,state);}
  if(!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize recovery snapshot");
  lastRecoverySignature=signature;recoverySignatureKnown=true;if(manual)bridgeStatus("Recovery snapshot saved: "+file.getFileName()+" (local asset references; "+juce::String(int(protectedSlots))+" protected slots)");if(protectedSlots)setInfo("Recovery saved; damaged or unsafe slots preserved: "+juce::String(int(protectedSlots)));
 }
 void requestFolderSave(const juce::var& payload,bool forceChoose=true){
  if(!loaded||!updateIdle()||scanActive||recallBlocked())throw std::runtime_error("Stop active work and send the arrangement first.");
  auto snapshot=packageSnapshot(payload);auto json=packageComposition(payload);auto rack=captureRack();orion::verifyCompositionSnapshot(rack,snapshot.first,snapshot.second);
  auto project=std::make_shared<orion::FolderManifest>(orion::FolderManifest{std::move(json),std::move(rack)});
  auto target=orion::folderSaveTarget(forceChoose,confirmedSaveRoot!=juce::File(),confirmedSaveRoot.isDirectory());
  if(target==orion::SaveTarget::UnavailableFolder)throw std::runtime_error("Confirmed project folder is unavailable. Reconnect it or use Save session as...");
  fullSaveInProgress=true;setEnabled(false);
  auto safe=juce::Component::SafePointer<Player>(this);auto saveTo=[safe,project](juce::File root){
   if(!safe)return;if(!root.isDirectory()){safe->cancelTransition("Full session save cancelled or folder unavailable; studio remains open.");return;}try{
    if(safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Finish recording or plugin loading first.");
    {const juce::ScopedLock l(safe->lock);safe->resetLocked();}
    auto assets=root.getChildFile("ORION Assets");auto assetDir=fsPath(assets);
    if(std::filesystem::is_symlink(assetDir)||!assets.createDirectory().wasOk()||std::filesystem::canonical(assetDir).parent_path()!=std::filesystem::canonical(fsPath(root)))throw std::runtime_error("Cannot create safe asset directory");
    auto saved=*project;std::map<std::string,std::string> paths;size_t copied=0,reused=0;
    orion::forEachAsset(saved.rack,[&](std::string& ref){auto found=paths.find(ref);if(found!=paths.end()){ref=found->second;return;}
     auto original=ref;auto path=juce::String::fromUTF8(original.c_str());if(!juce::File::isAbsolutePath(path))throw std::runtime_error("Invalid source WAV path");
     juce::File source(path);safe->openWave(source);auto sourcePath=fsPath(source);auto key=orion::inspectWave(sourcePath).name();auto target=assets.getChildFile(juce::String(key));
     if(target.exists()){auto existing=orion::resolveManagedAsset(assetDir,key);if(!orion::equalAssets(sourcePath,existing))throw std::runtime_error("Asset fingerprint collision or changed source");++reused;}
     else{auto free=assets.getBytesFreeOnVolume();if(free>=0&&uint64_t(free)<uint64_t(source.getSize())+4096)throw std::runtime_error("Not enough disk space for asset");
      juce::TemporaryFile temp(target);std::ifstream in(sourcePath,std::ios::binary);std::ofstream out(fsPath(temp.getFile()),std::ios::binary|std::ios::trunc);if(!in||!out)throw std::runtime_error("Cannot copy WAV asset");
      auto check=orion::fingerprintWave(in,&out);out.close();if(!out||check.name()!=key||orion::inspectWave(fsPath(temp.getFile())).name()!=key)throw std::runtime_error("Asset changed during copy or copy verification failed");
      if(target.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize managed WAV");++copied;
     }
     paths.emplace(original,key);ref=key;
    });
    size_t equipmentCopied=0,equipmentReused=0;std::map<std::string,std::string> equipmentPaths;
    for(auto& node:saved.rack.generationHistory.nodes){auto& ref=node.equipmentPath;if(ref.empty())continue;auto found=equipmentPaths.find(ref);if(found!=equipmentPaths.end()){ref=found->second;continue;}
     auto original=ref;juce::String path(ref);if(!juce::File::isAbsolutePath(path))throw std::runtime_error("Invalid equipment source path");auto bytes=orion::loadEquipmentAsset(fsPath(juce::File(path)));auto key=orion::equipmentAssetName(orion::fingerprintEquipment(bytes));auto target=assets.getChildFile(juce::String(key));
     if(target.exists()){auto existing=orion::resolveManagedEquipment(assetDir,key);if(orion::loadEquipmentAsset(existing)!=bytes)throw std::runtime_error("Equipment fingerprint collision");++equipmentReused;}
     else{auto free=assets.getBytesFreeOnVolume();if(free>=0&&uint64_t(free)<bytes.size()+4096)throw std::runtime_error("Insufficient disk space for equipment");juce::TemporaryFile temp(target);if(!temp.getFile().replaceWithData(bytes.data(),bytes.size())||orion::loadEquipmentAsset(fsPath(temp.getFile()))!=bytes||target.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize managed equipment");++equipmentCopied;}
     equipmentPaths.emplace(original,key);ref=key;
    }
    auto file=root.getChildFile("Session "+juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S")+"-"+juce::Uuid().toString().substring(0,8)+".orion-session");
    juce::TemporaryFile temp(file);{std::ofstream out(fsPath(temp.getFile()),std::ios::binary|std::ios::trunc);orion::writeFolderManifest(out,saved);out.close();if(!out)throw std::runtime_error("Cannot save session manifest");}
    {std::ifstream check(fsPath(temp.getFile()),std::ios::binary);auto verified=orion::readFolderManifest(check);if(verified.composition!=saved.composition||orion::writeRack(verified.rack)!=orion::writeRack(saved.rack))throw std::runtime_error("Session manifest verification failed");}
    if(file.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize session manifest");
    safe->bridgeStatus("Session snapshot saved: "+file.getFileName()+" | "+juce::String(int(copied))+" new / "+juce::String(int(reused))+" reused WAVs | "+juce::String(int(equipmentCopied))+" new / "+juce::String(int(equipmentReused))+" reused equipment files");safe->setProjectRecordingDirectory(root.getChildFile("Recordings"));safe->confirmedSaveRoot=root;safe->recoverySourceFile=file;safe->confirmSessionBaseline(project->composition,project->rack);safe->rememberProject(file);safe->lastFullSave="Last full save: "+file.getFileName();safe->setInfo("Directory project saved; previous snapshots retained.");safe->releaseSaveControls();safe->fullSaveInProgress=false;auto intent=safe->transitionIntent;if(!intent)safe->setEnabled(true);if(orion::mayContinueAfterSave(true,false,intent!=0))juce::MessageManager::callAsync([safe,intent]{if(safe){safe->releaseSaveControls();safe->transitionIntent=0;safe->completeTransition(intent);}});
   }catch(const std::exception& e){safe->cancelTransition("Project save failed: "+juce::String(e.what()));safe->bridgeStatus("Project save failed: "+juce::String(e.what()));}
  };
  if(target==orion::SaveTarget::ReuseFolder){auto root=confirmedSaveRoot;juce::MessageManager::callAsync([saveTo,root]{saveTo(root);});return;}
  auto start=confirmedSaveRoot.isDirectory()?confirmedSaveRoot:juce::File::getSpecialLocation(juce::File::userMusicDirectory);
  chooser=std::make_unique<juce::FileChooser>("Choose a dedicated ORION session folder",start,"");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[saveTo](const juce::FileChooser& f){saveTo(f.getResult());});
 }
 void requestPackageSave(const juce::var& payload){
  if(!loaded||!updateIdle()||scanActive||recallBlocked())throw std::runtime_error("Send the composition to native and stop active work first.");
  auto snapshot=packageSnapshot(payload);auto json=packageComposition(payload);
  auto rack=captureRack();orion::verifyCompositionSnapshot(rack,snapshot.first,snapshot.second);
  auto originalRack=std::make_shared<orion::Rack>(rack);auto package=std::make_shared<orion::ProjectPackage>();package->composition=std::move(json);package->rack=std::move(rack);
  size_t used=0;std::vector<std::string> paths;
  orion::forEachAsset(package->rack,[&](std::string& ref){auto it=std::find(paths.begin(),paths.end(),ref);size_t index=size_t(it-paths.begin());if(it==paths.end()){
    auto path=juce::String::fromUTF8(ref.c_str());if(!juce::File::isAbsolutePath(path))throw std::runtime_error("Invalid WAV path");
    juce::File source(path);auto n=source.getSize();if(!source.existsAsFile()||n<12||uint64_t(n)>orion::assetLimit-used)throw std::runtime_error("Missing or oversized audio source: "+source.getFileName().toStdString());
    juce::MemoryBlock bytes;if(!source.loadFileAsData(bytes)||bytes.getSize()>orion::assetLimit-used)throw std::runtime_error("Cannot read audio source");
    used+=bytes.getSize();package->waves.emplace_back(static_cast<const char*>(bytes.getData()),bytes.getSize());paths.push_back(ref);
   }ref=orion::assetName(index);});
  std::map<std::string,std::string> equipmentPaths;
  for(auto& node:package->rack.generationHistory.nodes){auto& ref=node.equipmentPath;if(ref.empty())continue;auto found=equipmentPaths.find(ref);if(found!=equipmentPaths.end()){ref=found->second;continue;}
   auto original=ref;juce::String path(ref);if(!juce::File::isAbsolutePath(path))throw std::runtime_error("Invalid equipment source path");auto bytes=orion::loadEquipmentAsset(fsPath(juce::File(path)));orion::readGenerationEquipment(bytes);
   auto existing=std::find(package->equipment.begin(),package->equipment.end(),bytes);size_t index=size_t(existing-package->equipment.begin());
   if(existing==package->equipment.end()){if(bytes.size()>orion::assetLimit-used)throw std::runtime_error("Project assets exceed 256 MiB; use Save session folder");used+=bytes.size();package->equipment.push_back(std::move(bytes));}
   ref=orion::packageEquipmentName(index);equipmentPaths.emplace(original,ref);
  }
  orion::validatePackage(*package);
  fullSaveInProgress=true;setEnabled(false);
  chooser=std::make_unique<juce::FileChooser>("Save complete ORION project",juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("ORION.orion-project"),"*.orion-project");
  auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,package,originalRack](const juce::FileChooser& f){
   if(!safe)return;if(f.getResult()==juce::File()){safe->cancelTransition("Full project save cancelled.");return;}try{auto file=f.getResult().withFileExtension("orion-project");if(file.exists())throw std::runtime_error("Choose a new filename; existing project files are not overwritten.");
    juce::TemporaryFile temp(file);{std::ofstream out(std::filesystem::u8path(temp.getFile().getFullPathName().toStdString()),std::ios::binary|std::ios::trunc);orion::writePackage(out,*package);out.close();if(!out)throw std::runtime_error("Project write failed");}
    {std::ifstream check(fsPath(temp.getFile()),std::ios::binary);orion::verifyPackageReadback(check,*package);}
    if(file.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize project file");
    safe->releaseSaveControls();safe->fullSaveInProgress=false;safe->setEnabled(true);safe->setProjectRecordingDirectory(file.getSiblingFile(file.getFileNameWithoutExtension()+" Recordings"));safe->recoverySourceFile=file;safe->confirmSessionBaseline(package->composition,*originalRack);safe->rememberProject(file);safe->lastFullSave="Last full save: "+file.getFileName();safe->bridgeStatus("Complete project saved: "+file.getFileName());safe->setInfo("Project saved · "+juce::String(int(package->waves.size()))+" WAV assets / "+juce::String(int(package->equipment.size()))+" equipment snapshots.");
   }catch(const std::exception& e){safe->cancelTransition("Project save failed: "+juce::String(e.what()));safe->bridgeStatus("Project save failed: "+juce::String(e.what()));}
  });
 }
 void sendProjectOpen(std::unique_ptr<orion::ProjectPackage> package,juce::File recordDir={},juce::File saveRoot={},juce::File openedFile={},bool relinked=false){
  if(!updateIdle()||scanActive||vinylPending)throw std::runtime_error("Finish active studio work first");
  auto json=juce::String::fromUTF8(package->composition.data(),int(package->composition.size()));if(!juce::JSON::parse(json).isObject())throw std::runtime_error("Invalid composition JSON");
  if(pendingPackage||pendingApplyToken.isNotEmpty()||saveHold())throw std::runtime_error("Finish current project transition first");pendingRelinked=relinked;pendingToken=juce::Uuid().toString();pendingOpenAt=juce::Time::getMillisecondCounterHiRes();pendingRecordingDirectory=recordDir;pendingSaveRoot=saveRoot;pendingOpenedFile=openedFile;pendingPackage=std::move(package);setEnabled(false);juce::var msg(new juce::DynamicObject());auto* o=msg.getDynamicObject();o->setProperty("token",pendingToken);o->setProperty("composition",json);
  if(composer)composer->emitEventIfBrowserIsVisible("orion-package-check",msg);
 }
 struct DependencyCandidate {size_t index=0;std::string path;juce::String label;};
 juce::String dependencyReport(const orion::ProjectPackage& package,std::vector<DependencyCandidate>& candidates){
  candidates.clear();juce::String report;int ready=0,missing=0,blocked=0,invalid=0;
  auto inspect=[&](const orion::Rack& rack,const juce::String& heading,bool live){
   report<<heading<<"\n";
   for(size_t i=0;i<rack.plugins.size();i++){auto& p=rack.plugins[i];auto xml=juce::parseXML(juce::String::fromUTF8(p.description.data(),int(p.description.size())));juce::PluginDescription desc;
    auto prefix="Track "+juce::String(p.track)+" / slot "+juce::String(p.slot)+": ";
    if(!xml||!desc.loadFromXml(*xml)||desc.pluginFormatName!="VST3"||!juce::File::isAbsolutePath(desc.fileOrIdentifier)){++invalid;report<<prefix<<"Invalid descriptor\n";continue;}
    auto file=juce::File(desc.fileOrIdentifier);auto key=libraryKey(file);report<<prefix<<desc.name<<" | "<<desc.manufacturerName<<" | saved version "<<desc.version<<" | UID "<<juce::String(desc.uniqueId)<<"\n"<<desc.fileOrIdentifier<<"\n";
    if(library.blocked(key)||pluginDiscovery.failure(desc).isNotEmpty()||!libraryWritable||pluginRecoveryPending){++blocked;report<<"BLOCKED / library unavailable or quarantined\n";}
    else if(!file.exists()||!file.hasFileExtension("vst3")){++missing;report<<"MISSING\n";if(live)for(auto& path:orion::relocationCandidates(library,key,desc.name.toStdString(),desc.isInstrument)){juce::File candidate{juce::String(path)};if(candidate.exists()&&candidate.hasFileExtension("vst3")){candidates.push_back({i,path,desc.name+" / "+candidate.getFullPathName()});report<<"  Possible relocation: "<<candidate.getFullPathName()<<"\n";}}}
    else{++ready;report<<"PRESENT / not yet loaded or version-verified\n";}
   }report<<"\n";
  };
  inspect(package.rack,"CURRENT RACK",true);
  for(auto& n:package.rack.generationHistory.nodes){if(n.equipmentPath.empty())continue;try{std::string bytes;bool embedded=false;for(size_t i=0;i<package.equipment.size();i++)if(n.equipmentPath==orion::packageEquipmentName(i)){bytes=package.equipment[i];embedded=true;break;}if(!embedded){auto path=std::filesystem::u8path(n.equipmentPath);if(!path.is_absolute())throw std::runtime_error("Unresolved equipment path");bytes=orion::loadEquipmentAsset(path);}inspect(orion::readGenerationEquipment(bytes),"ARCHIVED GENERATION: "+juce::String(n.name),false);}catch(const std::exception& e){report<<"Archived equipment unavailable: "<<juce::String(n.name)<<" / "<<juce::String(e.what())<<"\n";}}
  return "Present slots: "+juce::String(ready)+" | Missing: "+juce::String(missing)+" | Blocked: "+juce::String(blocked)+" | Invalid: "+juce::String(invalid)+"\nSaved versions and candidate paths are descriptive; actual identity is checked during normal load.\n\n"+report;
 }
 void stageProjectOpen(std::unique_ptr<orion::ProjectPackage> package,juce::File recordDir={},juce::File saveRoot={},juce::File openedFile={}){
  if(package->rack.plugins.empty()&&std::none_of(package->rack.generationHistory.nodes.begin(),package->rack.generationHistory.nodes.end(),[](auto& n){return !n.equipmentPath.empty();})){sendProjectOpen(std::move(package),recordDir,saveRoot,openedFile);return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto staged=std::make_shared<std::unique_ptr<orion::ProjectPackage>>(std::move(package));auto candidates=std::make_shared<std::vector<DependencyCandidate>>();auto relinked=std::make_shared<bool>(false);
  struct Panel final:juce::Component{
   juce::TextEditor report;juce::ComboBox choice;juce::TextButton relink{"Use selected candidate"},normal{"Open trusted project"},safeOpen{"Open without plugins"};juce::Label status;
   std::function<juce::String(std::vector<DependencyCandidate>&)> inspect;std::function<void(int)> replace;std::function<void(bool)> open;std::vector<DependencyCandidate> options;
   Panel(bool safeMode,std::function<juce::String(std::vector<DependencyCandidate>&)> i,std::function<void(int)> r,std::function<void(bool)> o):inspect(std::move(i)),replace(std::move(r)),open(std::move(o)){
    for(auto* c:std::array<juce::Component*,6>{&report,&choice,&relink,&normal,&safeOpen,&status})addAndMakeVisible(*c);report.setMultiLine(true);report.setReadOnly(true);report.setScrollbarsShown(true);normal.setEnabled(!safeMode);
    refresh();status.setText("No plugin code loaded during inspection. Choose safe open if uncertain.",juce::dontSendNotification);
    relink.onClick=[this]{try{if(choice.getSelectedId()<1)throw std::runtime_error("Select a relocation candidate");replace(choice.getSelectedId()-1);refresh();status.setText("Staged descriptor updated; actual identity checked on load.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    auto proceed=[this](bool safe){try{open(safe);normal.setEnabled(false);safeOpen.setEnabled(false);relink.setEnabled(false);status.setText("Opening staged project. Original archive unchanged.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};normal.onClick=[proceed]{proceed(false);};safeOpen.onClick=[proceed]{proceed(true);};setSize(960,650);
   }
   void refresh(){report.setText(inspect(options),false);choice.clear(juce::dontSendNotification);for(size_t i=0;i<options.size();i++)choice.addItem(options[i].label,int(i+1));choice.setTextWhenNothingSelected("Select possible relocated plugin");relink.setEnabled(!options.empty());}
   void resized()override{auto r=getLocalBounds().reduced(14);auto top=r.removeFromTop(36);choice.setBounds(top.removeFromLeft(650).reduced(2));relink.setBounds(top.reduced(2));auto row=r.removeFromBottom(40);normal.setBounds(row.removeFromLeft(300).reduced(2));safeOpen.setBounds(row.removeFromLeft(300).reduced(2));status.setBounds(r.removeFromBottom(34));report.setBounds(r.reduced(2));}
  };
  auto panel=std::make_unique<Panel>(pendingSafeOpen,[safe,staged,candidates](std::vector<DependencyCandidate>& options){if(!safe||!*staged)throw std::runtime_error("Project no longer staged");auto report=safe->dependencyReport(**staged,*candidates);options=*candidates;return report;},[safe,staged,candidates,relinked](int i){
   if(!safe||!*staged||i<0||size_t(i)>=candidates->size())throw std::runtime_error("Invalid relocation selection");auto c=candidates->at(size_t(i));auto& p=(*staged)->rack.plugins.at(c.index);auto xml=juce::parseXML(juce::String(p.description));juce::PluginDescription desc;if(!xml||!desc.loadFromXml(*xml))throw std::runtime_error("Invalid saved descriptor");
   auto allowed=orion::relocationCandidates(safe->library,safe->libraryKey(juce::File(desc.fileOrIdentifier)),desc.name.toStdString(),desc.isInstrument);if(std::find(allowed.begin(),allowed.end(),c.path)==allowed.end()||!juce::File(juce::String(c.path)).exists())throw std::runtime_error("Candidate no longer available");desc.fileOrIdentifier=juce::String(c.path);auto next=desc.createXml();if(!next)throw std::runtime_error("Cannot update descriptor");p.description=next->toString().toStdString();*relinked=true;
  },[safe,staged,recordDir,saveRoot,openedFile,relinked](bool safeMode){if(!safe||!*staged)throw std::runtime_error("Project no longer staged");safe->pendingSafeOpen=safeMode;safe->sendProjectOpen(std::move(*staged),recordDir,saveRoot,openedFile,*relinked);});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION project plugin dependencies";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void finishFolderOpen(const orion::FolderManifest& original,const orion::FolderAssetInspection& inspection,juce::File recordDir,juce::File openedFile){
  auto manifest=orion::restoreFolderReferences(original,inspection);auto package=std::make_unique<orion::ProjectPackage>();package->composition=std::move(manifest.composition);package->rack=std::move(manifest.rack);stageProjectOpen(std::move(package),recordDir,recordDir.getParentDirectory(),openedFile);
 }
 void offerFolderRecovery(std::shared_ptr<orion::FolderManifest> manifest,juce::File primary,bool safeMode,const orion::FolderAssetInspection& inspection,juce::File openedFile){
  auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component{
   juce::TextEditor report;juce::TextButton choose{"Choose alternate asset folder"};juce::Label status;
   std::function<void(juce::Component::SafePointer<Panel>)> select;
   Panel(std::string text,std::function<void(juce::Component::SafePointer<Panel>)> fn):select(std::move(fn)){
    addAndMakeVisible(report);addAndMakeVisible(choose);addAndMakeVisible(status);report.setMultiLine(true);report.setReadOnly(true);report.setScrollbarsShown(true);report.setText(juce::String(text),false);status.setText("Only exact fingerprint matches are accepted. Original files are not changed.",juce::dontSendNotification);choose.onClick=[this]{select(juce::Component::SafePointer<Panel>(this));};setSize(850,460);
   }
   void resized()override{auto r=getLocalBounds().reduced(14);choose.setBounds(r.removeFromBottom(38).reduced(2));status.setBounds(r.removeFromBottom(36));report.setBounds(r.reduced(2));}
  };
  auto panel=std::make_unique<Panel>(orion::folderAssetReport(inspection),[safe,manifest,primary,safeMode,openedFile](juce::Component::SafePointer<Panel> panel){
   if(!safe||!panel)return;safe->chooser=std::make_unique<juce::FileChooser>("Choose folder containing original fingerprint-named assets",primary.getParentDirectory(),"");
   safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe,manifest,primary,safeMode,panel,openedFile](const juce::FileChooser& f){
    if(!safe||!panel||!f.getResult().isDirectory())return;
    try{auto alternate=f.getResult();auto child=alternate.getChildFile("ORION Assets");if(child.isDirectory())alternate=child;
     auto report=orion::inspectFolderAssets(*manifest,fsPath(primary),fsPath(alternate));panel->report.setText(juce::String(orion::folderAssetReport(report)),false);
     if(!report.failures.empty()){panel->status.setText("Assets still unresolved. Choose another folder containing all remaining assets.",juce::dontSendNotification);return;}
     safe->pendingSafeOpen=safeMode;safe->finishFolderOpen(*manifest,report,primary.getParentDirectory().getChildFile("Recordings"),openedFile);panel->status.setText("Verified assets relinked. Save a new session snapshot after opening.",juce::dontSendNotification);panel->choose.setEnabled(false);
    }catch(const std::exception& e){panel->status.setText(juce::String(e.what()),juce::dontSendNotification);}
   });
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION missing asset recovery";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 static juce::String recoverySourceStatus(const std::string& source,const juce::File& checkpoint){
  if(source.empty())return "No confirmed source snapshot recorded.";
  juce::File saved{juce::String(source)};if(!saved.existsAsFile()||std::filesystem::is_symlink(fsPath(saved)))return "Recorded source snapshot unavailable.";
  auto s=saved.getLastModificationTime(),c=checkpoint.getLastModificationTime();
  return "Recorded source file modified: "+s.formatted("%Y-%m-%d %H:%M:%S")+"\n"+(c>s?"Checkpoint file is newer than recorded source.":c<s?"Recorded source file is newer than checkpoint.":"File modification timestamps match.")+" Timestamp comparison only; not a content comparison or a search for newer session snapshots.";
 }
 void showRecoveryCheckpoints(){
  if(!transitionIdle())throw std::runtime_error("Finish current operation before inspecting recovery");
  auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component{
   juce::ComboBox choice;juce::TextEditor report;juce::TextButton inspect{"Verify assets"},restore{"Open safely"},reveal{"Show recovery folder"},refresh{"Refresh"};juce::Label status;std::vector<juce::File> files;juce::Component::SafePointer<Player> owner;
   Panel(juce::Component::SafePointer<Player> p):owner(p){for(auto* c:std::array<juce::Component*,7>{&choice,&report,&inspect,&restore,&reveal,&refresh,&status})addAndMakeVisible(*c);report.setMultiLine(true);report.setReadOnly(true);choice.onChange=[this]{describe(false);};inspect.onClick=[this]{describe(true);};restore.onClick=[this]{try{if(!owner)throw std::runtime_error("Studio closed");auto file=selected();if(file.hasFileExtension("orion-draft")){owner->exportRecoveryDraft(file);return;}auto safe=owner;auto stamp=file.getLastModificationTime();auto size=file.getSize();if(auto* w=findParentComponentOfClass<juce::DialogWindow>()){w->setVisible(false);w->exitModalState(0);}juce::MessageManager::callAsync([safe,file,stamp,size]{if(!safe)return;safe->selectedCheckpoint=file;safe->selectedCheckpointTime=stamp;safe->selectedCheckpointSize=size;safe->requestTransition(7);});}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};reveal.onClick=[] {auto dir=Player::recoveryDirectory();if(dir.isDirectory())dir.revealToUser();};refresh.onClick=[this]{load();};setSize(900,490);load();}
   juce::File selected(){int i=choice.getSelectedId()-1;if(i<0||size_t(i)>=files.size())throw std::runtime_error("Select checkpoint");return files[size_t(i)];}
   void load(){files.clear();choice.clear(juce::dontSendNotification);auto dir=Player::recoveryDirectory();if(dir.isDirectory()&&!std::filesystem::is_symlink(Player::fsPath(dir)))for(size_t i=0;i<orion::recoverySlots;++i){auto f=dir.getChildFile("Recovery "+juce::String(int(i+1)).paddedLeft('0',2)+".orion-recovery");if(f.exists()||std::filesystem::is_symlink(Player::fsPath(f)))files.push_back(f);}auto drafts=Player::draftDirectory();if(drafts.isDirectory()&&!std::filesystem::is_symlink(Player::fsPath(drafts)))for(size_t i=0;i<orion::recoverySlots;++i){auto f=drafts.getChildFile("Draft "+juce::String(int(i+1)).paddedLeft('0',2)+".orion-draft");if(f.exists()||std::filesystem::is_symlink(Player::fsPath(f)))files.push_back(f);}std::sort(files.begin(),files.end(),[](auto& a,auto& b){return a.getLastModificationTime()>b.getLastModificationTime();});for(size_t i=0;i<files.size();++i)choice.addItem(files[i].getFileName()+" / "+files[i].getLastModificationTime().formatted("%Y-%m-%d %H:%M:%S"),int(i+1));if(!files.empty())choice.setSelectedId(1,juce::dontSendNotification);describe(false);}
   void describe(bool verify){try{auto file=selected();inspect.setEnabled(!file.hasFileExtension("orion-draft"));restore.setButtonText(file.hasFileExtension("orion-draft")?"Export composition":"Open safely");if(file.hasFileExtension("orion-draft")){auto draft=Player::readDraftFile(file);report.setText("COMPOSITION ONLY — "+juce::String(draft.date)+"\n"+juce::String(draft.projectKey)+"\n"+juce::String(draft.sourceFile)+"\n"+Player::recoverySourceStatus(draft.sourceFile,file)+"\n\nExport JSON, then import in composer. No plugin states, native mixer or WAV files included. The current session is not replaced by export.",false);restore.setEnabled(true);status.setText("Separate unsent composition",juce::dontSendNotification);return;}auto state=Player::readCheckpoint(file);auto refs=orion::recoveryReferences(state);juce::String text;text<<"Local recovery checkpoint / "<<juce::String(state.date)<<"\nProject: "<<juce::String(state.projectKey.empty()?"Legacy / unknown":state.projectKey)<<"\nConfirmed source: "<<juce::String(state.sourceFile.empty()?"None":state.sourceFile)<<"\n"<<Player::recoverySourceStatus(state.sourceFile,file)<<"\nTracks: "<<int(state.rack.session.tracks.size())<<" / Plugin states: "<<int(state.rack.plugins.size())<<" / Local asset references: "<<int(refs.size())<<"\n\nRecovery opens without activating plugins. WAV files and equipment snapshots are not embedded.\n";size_t failures=0;for(auto& ref:refs){juce::File f{juce::String(ref)};try{if(!f.existsAsFile()||std::filesystem::is_symlink(Player::fsPath(f)))throw std::runtime_error("Missing or unsafe local asset");if(verify){auto key=f.getFileName().toStdString();if(orion::validAssetName(key))orion::resolveManagedAsset(Player::fsPath(f.getParentDirectory()),key);else if(orion::validEquipmentAssetName(key))orion::resolveManagedEquipment(Player::fsPath(f.getParentDirectory()),key);else if(f.hasFileExtension("wav"))orion::inspectWave(Player::fsPath(f));else orion::loadEquipmentAsset(Player::fsPath(f));}text<<(verify?"READABLE / ":"PRESENT / ")<<f.getFullPathName()<<"\n";}catch(const std::exception& e){++failures;text<<"FAIL / "<<juce::String(e.what())<<" / "<<f.getFullPathName()<<"\n";}}if(verify)text<<"\nUnmanaged paths have no stored fingerprint: readability is not proof of original contents.\n";report.setText(text,false);restore.setEnabled(failures==0);status.setText(juce::String(int(failures))+" unavailable references",juce::dontSendNotification);}catch(const std::exception& e){report.setText(juce::String(e.what())+"\nDamaged or unrelated slots are preserved, never rotated over.",false);restore.setEnabled(false);status.setText("No usable selected checkpoint",juce::dontSendNotification);}}
   void resized()override{auto r=getLocalBounds().reduced(12);choice.setBounds(r.removeFromTop(36));status.setBounds(r.removeFromBottom(32));auto row=r.removeFromBottom(38);int n=4;for(auto* b:{&inspect,&restore,&reveal,&refresh})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));report.setBounds(r.reduced(2));}
  };
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(new Panel(safe));o.dialogTitle="ORION / Recovery checkpoints";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 static orion::RecoveryManifest readCheckpoint(const juce::File& f){if(!f.existsAsFile()||std::filesystem::is_symlink(fsPath(f))||f.getSize()<8||uint64_t(f.getSize())>orion::recoveryFileLimit)throw std::runtime_error("Invalid checkpoint file");std::ifstream in(fsPath(f),std::ios::binary);return orion::readRecovery(in);}
 void openCheckpoint(const juce::File& f){
  if(loadingPlugin||captureActive.load()||printing||pendingPackage)throw std::runtime_error("Finish current operation first");auto state=readCheckpoint(f);auto package=std::make_unique<orion::ProjectPackage>();package->composition=std::move(state.composition);package->rack=std::move(state.rack);orion::forEachAsset(package->rack,[&](const std::string& ref){auto file=juce::File(juce::String(ref));if(std::filesystem::is_symlink(fsPath(file)))throw std::runtime_error("Unsafe recovery asset");auto key=file.getFileName().toStdString();if(orion::validAssetName(key))orion::resolveManagedAsset(fsPath(file.getParentDirectory()),key);openWave(file);});for(auto& n:package->rack.generationHistory.nodes)if(!n.equipmentPath.empty()){juce::File file{juce::String(n.equipmentPath)};if(std::filesystem::is_symlink(fsPath(file)))throw std::runtime_error("Unsafe recovery equipment");auto key=file.getFileName().toStdString();if(orion::validEquipmentAssetName(key))orion::resolveManagedEquipment(fsPath(file.getParentDirectory()),key);else orion::loadEquipmentAsset(fsPath(file));}pendingSafeOpen=true;stageProjectOpen(std::move(package));
 }
 static juce::File recentProjectsFile(){return studioProfileDirectory().getChildFile("Recent projects v1.xml");}
 void rememberProject(const juce::File& file)noexcept{try{juce::InterProcessLock guard("ORION-recent-projects-v1");if(!guard.enter(0))return;orion::RecentProjects list;try{list.read(recentProjectsFile());}catch(...){return;}list.remember(file);list.write(recentProjectsFile());}catch(...){}}
 void showProjectBrowser(){
  if(!transitionIdle()){setInfo("Finish active work and close studio dialogs first.");return;}
  struct Panel final:juce::Component{
   juce::ComboBox projects,snapshots;juce::TextEditor detail;juce::TextButton open{"Open selected"},safeOpen{"Open safely"},browse{"Browse files..."},refresh{"Refresh"},recover{"Recovery checkpoints"};std::vector<juce::File> entries,history;std::function<void(int,juce::File,bool)> action;
   Panel(std::function<void(int,juce::File,bool)> fn):action(std::move(fn)){
    for(auto* c:std::array<juce::Component*,8>{&projects,&snapshots,&detail,&open,&safeOpen,&browse,&refresh,&recover})addAndMakeVisible(*c);detail.setMultiLine(true);detail.setReadOnly(true);projects.onChange=[this]{loadHistory();};snapshots.onChange=[this]{describe();};
    open.onClick=[this]{choose(false);};safeOpen.onClick=[this]{choose(true);};browse.onClick=[this]{finish(4,{},false);};recover.onClick=[this]{finish(6,{},true);};refresh.onClick=[this]{load();};setSize(850,420);load();
   }
   void finish(int intent,juce::File f,bool safe){auto callback=action;if(auto* w=findParentComponentOfClass<juce::DialogWindow>()){w->setVisible(false);w->exitModalState(0);}juce::MessageManager::callAsync([callback,intent,f,safe]{callback(intent,f,safe);});}
   void choose(bool safe){int i=snapshots.getSelectedId()-1;if(i>=0&&size_t(i)<history.size()&&history[size_t(i)].existsAsFile())finish(5,history[size_t(i)],safe);}
   void load(){try{orion::RecentProjects list;list.read(Player::recentProjectsFile());entries=std::move(list.entries);projects.clear(juce::dontSendNotification);for(size_t i=0;i<entries.size();++i){auto& f=entries[i];auto name=f.hasFileExtension("orion-session")?f.getParentDirectory().getFileName():f.getFileNameWithoutExtension();projects.addItem(name+(f.existsAsFile()?"":" [last snapshot missing]"),int(i+1));}if(!entries.empty())projects.setSelectedId(1,juce::dontSendNotification);loadHistory();}catch(const std::exception& e){entries.clear();history.clear();projects.clear();snapshots.clear();detail.setText(juce::String(e.what()),false);open.setEnabled(false);safeOpen.setEnabled(false);}}
   void loadHistory(){history.clear();snapshots.clear(juce::dontSendNotification);int i=projects.getSelectedId()-1;if(i<0||size_t(i)>=entries.size()){describe();return;}try{auto f=entries[size_t(i)];history=orion::projectSnapshots(f);for(size_t k=0;k<history.size();++k)snapshots.addItem(history[k].getFileName()+(history[k]==f?" [last used]":""),int(k+1));auto found=std::find(history.begin(),history.end(),f);if(found!=history.end())snapshots.setSelectedId(int(found-history.begin()+1),juce::dontSendNotification);describe();}catch(const std::exception& e){detail.setText(juce::String(e.what()),false);open.setEnabled(false);safeOpen.setEnabled(false);}}
   void describe(){int i=snapshots.getSelectedId()-1;bool ready=i>=0&&size_t(i)<history.size()&&history[size_t(i)].existsAsFile();open.setEnabled(ready);safeOpen.setEnabled(ready);if(!ready){detail.setText("Select a snapshot explicitly. Missing projects remain listed. Browse files to locate a moved project. No files are opened automatically.",false);return;}auto f=history[size_t(i)];detail.setText(f.getFullPathName()+"\n"+f.getLastModificationTime().formatted("%Y-%m-%d %H:%M:%S")+"\nPresence only; asset and plugin validation runs during open. Open safely does not activate plugins.",false);}
   void resized()override{auto r=getLocalBounds().reduced(12);projects.setBounds(r.removeFromTop(38));snapshots.setBounds(r.removeFromTop(38));auto row=r.removeFromBottom(38);int n=5;for(auto* b:{&open,&safeOpen,&browse,&refresh,&recover})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));detail.setBounds(r.reduced(2));}
  };
  auto safe=juce::Component::SafePointer<Player>(this);juce::DialogWindow::LaunchOptions o;o.content.setOwned(new Panel([safe](int intent,juce::File file,bool safeMode){if(!safe)return;if(intent==6){try{safe->showRecoveryCheckpoints();}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}return;}safe->selectedProjectToOpen=file;safe->selectedProjectSafe=safeMode;safe->requestTransition(intent);}));o.dialogTitle="ORION project browser";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void requestPackageOpen(bool recovery=false,bool safeOpen=false,juce::File selected={}){
  if(!updateIdle()||scanActive||vinylPending||saveHold())throw std::runtime_error("Finish current project transition or active work first.");
  auto safe=juce::Component::SafePointer<Player>(this);auto openFile=[safe,safeOpen](juce::File file){if(!safe)return;try{
   if(!safe->updateIdle()||safe->scanActive||safe->vinylPending||safe->saveHold())throw std::runtime_error("Studio state changed; reopen the project chooser");safe->pendingSafeOpen=safeOpen;
   if(!file.existsAsFile()||std::filesystem::is_symlink(fsPath(file))||(!orion::projectFileType(file)&&!file.hasFileExtension("orion-recovery")))throw std::runtime_error("Selected project missing or unsupported");bool folder=file.hasFileExtension("orion-session"),recovery=file.hasFileExtension("orion-recovery");if(file.getSize()<8||uint64_t(file.getSize())>(recovery?orion::recoveryFileLimit:folder?orion::folderManifestLimit:orion::packageLimit))throw std::runtime_error("Invalid project file size");
   std::ifstream in(fsPath(file),std::ios::binary);auto package=std::make_unique<orion::ProjectPackage>();
   if(folder){auto manifest=std::make_shared<orion::FolderManifest>(orion::readFolderManifest(in));auto assets=file.getParentDirectory().getChildFile("ORION Assets");
    auto report=orion::inspectFolderAssets(*manifest,fsPath(assets));
    if(!report.failures.empty()){safe->offerFolderRecovery(manifest,assets,safe->pendingSafeOpen,report,file);safe->bridgeStatus("Project assets unresolved; use the recovery desk.");return;}
    safe->finishFolderOpen(*manifest,report,file.getParentDirectory().getChildFile("Recordings"),file);return;
   }else if(recovery){safe->openCheckpoint(file);return;}else *package=orion::readPackage(in);
   safe->stageProjectOpen(std::move(package),file.getSiblingFile(file.getFileNameWithoutExtension()+" Recordings"),{},file);
  }catch(const std::exception& e){safe->pendingPackage.reset();safe->pendingToken.clear();safe->bridgeStatus("Project open failed: "+juce::String(e.what()));}};
  if(selected!=juce::File()){openFile(selected);return;}
  chooser=std::make_unique<juce::FileChooser>("Open trusted ORION project",recovery?recoveryDirectory():juce::File(),safeOpen?"*.orion-project;*.orion-session;*.orion-recovery":recovery?"*.orion-recovery":"*.orion-project;*.orion-session");chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[openFile](const juce::FileChooser& f){if(f.getResult()!=juce::File())openFile(f.getResult());});
 }
 void failApplyAcknowledgement(){rackRestoreIncomplete=true;pendingApplyToken.clear();pendingBaselineValid=false;pendingBaselineComposition.clear();pendingRecentFile=juce::File();recallIncomplete=true;setProjectRecordingDirectory({});lastFullSave="Incomplete recall — reopen project";setEnabled(true);setInfo("Composition confirmation failed. Playback and full save blocked; reopen a project.");bridgeStatus("Project open failed: native rack restored but composition confirmation missing. Reopen a project.");}
 void finishProjectAcknowledgement(const juce::var& payload){
  auto* o=payload.getDynamicObject();if(!o||pendingApplyToken.isEmpty()||o->getProperty("token").toString()!=pendingApplyToken)return;
  try{if(!bool(o->getProperty("ok"))||packageComposition(payload)!=pendingBaselineComposition)throw std::runtime_error("Composition confirmation mismatch");}catch(...){failApplyAcknowledgement();return;}
  pendingApplyToken.clear();recallIncomplete=false;rackRestoreIncomplete=false;
  if(pendingBaselineValid)confirmSessionSignatures(pendingBaselineComposition,pendingStructural,pendingFull);
  if(pendingRecentFile!=juce::File()){recoverySourceFile=pendingRecentFile;rememberProject(pendingRecentFile);}
  lastFullSave=pendingRecentFile==juce::File()?"New or recovered project — save required":pendingRelinked?"Relinked project — save required":"Project recalled — check changes";
  pendingBaselineValid=false;pendingBaselineComposition.clear();pendingRecentFile=juce::File();setEnabled(true);
  setInfo(deferredCount()?"Project recalled with "+juce::String(deferredCount())+" deferred plugins; original states retained.":"Project recalled; composition confirmed.");
 }
 void completePackageOpen(const juce::var& payload){
  auto* o=payload.getDynamicObject();if(!o||!pendingPackage||o->getProperty("token").toString()!=pendingToken)return;
  auto token=pendingToken;auto package=std::move(pendingPackage);auto recordDir=pendingRecordingDirectory,saveRoot=pendingSaveRoot,openedFile=pendingOpenedFile;pendingOpenedFile=juce::File();pendingRecordingDirectory=juce::File();pendingSaveRoot=juce::File();pendingToken.clear();
  if(!bool(o->getProperty("ok")))throw std::runtime_error("Composition editor rejected the project: "+o->getProperty("error").toString().toStdString());
  auto snapshot=packageSnapshot(payload);orion::verifyCompositionSnapshot(package->rack,snapshot.first,snapshot.second);
  if(loadingPlugin||captureActive.load()||printing)throw std::runtime_error("Stop recording or plugin loading first.");
  // Extract only generated filenames to a unique local directory. Never use stored paths as extraction targets.
  juce::File folder;bool mutationStarted=false;
  try{if(!package->waves.empty()||!package->equipment.empty()){
   auto root=studioProfileDirectory().getChildFile("Imported projects");
   if(!root.createDirectory().wasOk())throw std::runtime_error("Cannot create project asset directory");
   folder=root.getChildFile(juce::Uuid().toString());if(!folder.createDirectory().wasOk())throw std::runtime_error("Cannot create unique asset directory");
   uint64_t required=4096;for(auto& w:package->waves)required+=w.size();for(auto& e:package->equipment)required+=e.size();auto free=folder.getBytesFreeOnVolume();if(free>=0&&uint64_t(free)<required)throw std::runtime_error("Insufficient disk space to extract project");
   for(size_t i=0;i<package->waves.size();i++){auto& w=package->waves[i];auto asset=folder.getChildFile(juce::String(orion::assetName(i)));if(!asset.replaceWithData(w.data(),w.size()))throw std::runtime_error("Cannot extract project WAV");juce::MemoryBlock readback;if(!asset.loadFileAsData(readback)||readback.getSize()!=w.size()||std::memcmp(readback.getData(),w.data(),w.size())!=0)throw std::runtime_error("Extracted WAV verification failed");}
   for(size_t i=0;i<package->equipment.size();i++){auto& e=package->equipment[i];auto asset=folder.getChildFile(juce::String(orion::packageEquipmentName(i)));if(!asset.replaceWithData(e.data(),e.size())||orion::loadEquipmentAsset(fsPath(asset))!=e)throw std::runtime_error("Cannot extract verified equipment snapshot");}
   orion::forEachAsset(package->rack,[&](std::string& ref){ref=folder.getChildFile(juce::String(ref)).getFullPathName().toStdString();});
   if(!package->equipment.empty())for(auto& n:package->rack.generationHistory.nodes)if(!n.equipmentPath.empty())n.equipmentPath=folder.getChildFile(juce::String(n.equipmentPath)).getFullPathName().toStdString();
  }
   pendingBaselineValid=orion::recallBaselineAllowed(openedFile!=juce::File(),true,pendingRelinked);pendingBaselineComposition=packageComposition(payload);if(pendingBaselineValid){pendingStructural=structuralSignature(package->rack);pendingFull=fullSignature(package->rack);}
   restoreRackData(std::move(package->rack),pendingSafeOpen,false,&mutationStarted);
  }catch(...){if(mutationStarted){rackRestoreIncomplete=true;recallIncomplete=true;setProjectRecordingDirectory({});lastFullSave="Incomplete rack recall — reopen project";setInfo("Rack recall failed after replacement began. Extracted audio retained; playback and saving blocked.");}else if(folder.isDirectory())folder.deleteRecursively();throw;}
  setProjectRecordingDirectory(recordDir);confirmedSaveRoot=saveRoot;pendingRecentFile=openedFile;lastFullSave="Project opening — waiting for editor";
  pendingApplyToken=token;pendingApplyAt=juce::Time::getMillisecondCounterHiRes();rackRestoreIncomplete=true;if(composer)composer->emitEventIfBrowserIsVisible("orion-package-loaded",token);
 }
#endif
 std::array<std::array<bool,16>,16> instrumentRoutes()const{
  std::array<std::array<bool,16>,16> routes{};for(size_t i=0;i<session.tracks.size();i++)for(int k=0;k<4;k++){auto& sl=instrumentSlot(channels[i],k);if(sl.ready&&sl.instance)for(int b=0;b<std::min(8,sl.instance->getBusCount(false));b++){int dest=orion::outputTarget(channels[i].outputs[k][b],int(i));if(dest>=0&&dest<int(session.tracks.size())&&sl.instance->getChannelCountOfBus(false,b)>0)routes[i][dest]=true;}}for(size_t target=0;target<session.tracks.size();target++)for(size_t source=0;source<session.tracks.size();source++)if(source!=target&&(channels[target].bleed[source].gain>0||orion::hasRoomPath(orion::roomRoutes(room,channels[source].placement,channels[target].placement,false))||(tape.enabled&&tape.crosstalk&&std::abs(int(source)-int(target))==1)))routes[source][target]=true;return routes;
 }
 void capturePerformance(int track,const float* l,const float* r,int n)noexcept{
  if(!printing||printing->failed||printing->ready)return;
  for(auto& take:printing->takes)if(take.track==track){take.capture(l,r,n,automationFrame,[&](const float* a,const float* b,size_t count){return take.wet->push(a,b,count);});if(take.failed||take.wet->failed.load())printing->failed=true;break;}
  printing->ready=std::all_of(printing->takes.begin(),printing->takes.end(),[](auto& t){return t.ready&&(!t.dry||t.dryProgress.ready);});
 }
 void captureDry(int track,const float* l,const float* r,int n)noexcept{
  if(!printing||printing->failed||printing->ready)return;
  for(auto& take:printing->takes)if(take.track==track&&take.dry){take.dryProgress.capture(l,r,n,automationFrame,[&](const float* a,const float* b,size_t count){return take.dry->push(a,b,count);});if(take.dryProgress.failed||take.dry->failed.load())printing->failed=true;break;}
 }
 static std::filesystem::path recoveryPath(const juce::File& file){return std::filesystem::u8path(file.getFullPathName().toStdString());}
 static juce::File recordingJournalDirectory(){return studioProfileDirectory().getChildFile("Interrupted recordings");}
 static juce::File prepareDirectRecordingJournal(const juce::File& source,double rate,int channels,uint64_t limit,std::unique_ptr<juce::InterProcessLock>& held){
  orion::RecordingJournal j;j.id=juce::Uuid().toString().toLowerCase().removeCharacters("-").toStdString();j.date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();
  if(!std::isfinite(rate)||rate<8000||rate>192000||std::floor(rate)!=rate)throw std::runtime_error("Recovery requires a supported integer sample rate");
  j.rate=uint32_t(rate);j.frames=limit;j.direct=true;j.channels=channels;auto name=source.getFullPathName().toStdString();j.streams.push_back({0,false,name,name});orion::validateRecordingJournal(j);
  auto folder=recordingJournalDirectory();if(!folder.createDirectory().wasOk())throw std::runtime_error("Cannot create recording journal directory");
  auto lock=std::make_unique<juce::InterProcessLock>("ORION-recording-"+juce::String(j.id));if(!lock->enter(0))throw std::runtime_error("Cannot lock recording journal");
  auto path=folder.getChildFile(juce::String(j.id)+".orion-recording");juce::TemporaryFile temp(path);std::ofstream out(recoveryPath(temp.getFile()),std::ios::binary|std::ios::trunc);orion::writeRecordingJournal(out,j);out.close();if(!out||path.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot persist direct recording recovery journal");held=std::move(lock);return path;
 }
 void relinkAsset(size_t index,bool dry,const juce::File& file){
  if(!loaded||printing||captureActive.load()||loadingPlugin||index>=audioClips.size())throw std::runtime_error("Session changed or recording active");
  auto copy=audioClips[index];if(dry&&!copy.spec.take)throw std::runtime_error("Dry association requires a performance take");
  auto original=dry?copy.spec.dryPath:copy.spec.path;
  auto path=file.getFullPathName().toStdString();if(dry&&path==copy.spec.path)throw std::runtime_error("Dry and wet must be separate files");
  auto reader=openWave(file);double rate=copy.resident()?copy.audio->rate:copy.diskRate;uint64_t frames=copy.resident()?copy.audio->left.size():copy.diskFrames;
  if(reader->sampleRate!=rate||uint64_t(reader->lengthInSamples)!=frames)throw std::runtime_error("Replacement must match original full sample rate and frame count");
  if(!original.empty()){auto name=juce::File(juce::String(original)).getFileName().toStdString();if(orion::validAssetName(name)&&orion::inspectWave(recoveryPath(file)).name()!=name)throw std::runtime_error("Managed asset fingerprint does not match");}
  if(dry)copy.spec.dryPath=path;else{if(path==copy.spec.dryPath)throw std::runtime_error("Dry and wet must be separate files");copy.spec.path=path;copy.unloadToDisk();}
  orion::validateClip(copy.spec,int(session.tracks.size()),session.bars*16,session.bpm);
  {const juce::ScopedLock l(lock);resetLocked();audioClips[index]=std::move(copy);++clipRevision;}
  setInfo("Audio reference updated; save project. Format/length verified; listen before use.");
 }
 static juce::MemoryBlock decodeComparison(const std::string& encoded){
  juce::MemoryBlock bytes;if(encoded.empty()||!bytes.fromBase64Encoding(juce::String::fromUTF8(encoded.data(),int(encoded.size())))||bytes.getSize()==0||bytes.getSize()>orion::pluginRawStateLimit)throw std::runtime_error("Invalid or empty comparison state");return bytes;
 }
 static juce::MemoryBlock captureComparison(juce::AudioPluginInstance& plugin){
  juce::MemoryBlock bytes;plugin.getStateInformation(bytes);if(bytes.getSize()==0||bytes.getSize()>orion::pluginRawStateLimit)throw std::runtime_error("Plugin returned no state or exceeds 6 MiB");return bytes;
 }
 void recallComparison(Slot& slot,int bank){
  auto desired=decodeComparison(slot.comparison.recall(bank));auto& plugin=*slot.instance;
  auto original=captureComparison(plugin);auto layout=plugin.getBusesLayout();
  try{
   plugin.setStateInformation(desired.getData(),int(desired.getSize()));
   if(plugin.getBusesLayout()!=layout)throw std::runtime_error("Comparison state changes the plugin bus layout");
   for(auto& lane:slot.automation)if(!parameterMatches(plugin,lane))throw std::runtime_error("Comparison state changes an automated parameter identity");
   rebuildLocked();
  }catch(...){
   try{plugin.setStateInformation(original.getData(),int(original.getSize()));if(plugin.getBusesLayout()!=layout&&!plugin.setBusesLayout(layout))throw std::runtime_error("Cannot restore plugin bus layout");for(auto& lane:slot.automation)if(!parameterMatches(plugin,lane))throw std::runtime_error("Cannot restore automated parameter layout");rebuildLocked();}
   catch(...){slot.ready=false;try{rebuildLocked();}catch(...){}throw std::runtime_error("Plugin state rollback failed; slot disabled. Save under a new name or reopen last good project.");}
   throw;
  }
 }
 bool auditionAltersSignal(){bool active=false;eachSlot([&](Slot& sl,bool){active|=sl.audition.altersSignal();});return active;}
 void showEffectAudition(){
  auto* slot=selectedSlot();if(!mixEditable()||selectedLayer()>=0||!slot||!slot->ready||!slot->instance){setInfo("Select a ready recording, mixing, group or master effect.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=pluginRevision;auto sessionRevision=clipRevision;auto* instance=slot->instance.get();
  struct Panel final:juce::Component,private juce::Timer{
   juce::Label title,meters,status;juce::TextButton measure{"Measure / processed"},bypass{"Latency-matched bypass"},match{"Use safe RMS match"},neutral{"Clear audition"};juce::Slider trim;
   std::function<juce::String()> read;std::function<void(int,float)> action;
   Panel(juce::String n,std::function<juce::String()> r,std::function<void(int,float)> a):read(std::move(r)),action(std::move(a)){
    for(auto* c:std::array<juce::Component*,8>{&title,&meters,&status,&measure,&bypass,&match,&neutral,&trim})addAndMakeVisible(*c);
    title.setText(n+" | Temporary effect audition",juce::dontSendNotification);trim.setRange(-12,12,.1);trim.setSliderStyle(juce::Slider::LinearHorizontal);trim.setTextBoxStyle(juce::Slider::TextBoxRight,false,90,28);trim.setTextValueSuffix(" dB");
    measure.onClick=[this]{run(1);};bypass.onClick=[this]{run(2);};match.onClick=[this]{run(3);};neutral.onClick=[this]{run(0);};trim.onDragEnd=[this]{run(4);};trim.onValueChange=[this]{if(!trim.isMouseButtonDown())run(4);};
    status.setText("Stop, select a mode, then Play the same arrangement. Clear audition before recording.",juce::dontSendNotification);setSize(760,300);startTimerHz(3);timerCallback();
   }
   void timerCallback()override{meters.setText(read(),juce::dontSendNotification);}
   void run(int op){try{action(op,float(trim.getValue()));status.setText("Updated. Restart playback to compare; temporary audition is not saved.",juce::dontSendNotification);timerCallback();}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void resized()override{auto r=getLocalBounds().reduced(12);title.setBounds(r.removeFromTop(34));meters.setBounds(r.removeFromTop(104));auto a=r.removeFromTop(40);measure.setBounds(a.removeFromLeft(245).reduced(2));bypass.setBounds(a.removeFromLeft(245).reduced(2));match.setBounds(a.reduced(2));auto b=r.removeFromTop(40);trim.setBounds(b.removeFromLeft(540).reduced(2));neutral.setBounds(b.reduced(2));status.setBounds(r);}
  };
  auto valid=[safe,slot,instance,revision,sessionRevision]{return safe&&safe->pluginRevision==revision&&safe->clipRevision==sessionRevision&&slot->instance.get()==instance&&slot->ready;};
  auto panel=std::make_unique<Panel>(slot->instance->getName(),[safe,slot,valid]()->juce::String{
   if(!valid())return "Plugin or session changed; reopen audition.";const juce::ScopedTryLock l(safe->lock);if(!l.isLocked())return "Audio processing...";
   auto& a=slot->audition;juce::String text; text<<"Mode: "<<(!a.enabled?"Off":a.bypass?"Delayed dry bypass":"Processed")<<" | Trim "<<juce::String(a.trimDb,1)<<" dB | Latency "<<a.latency<<" samples\n";
   if(a.input.count&&a.output.count)text<<"Input RMS "<<juce::String(a.input.rmsDb(),1)<<" dBFS | Peak "<<juce::String(a.input.peakDb(),1)<<" dBFS\nOutput RMS "<<juce::String(a.output.rmsDb(),1)<<" dBFS | Peak "<<juce::String(a.output.peakDb(),1)<<" dBFS\n";
   else text<<"No completed measurement yet.\n";
   if(a.measurable())text<<"RMS match "<<juce::String(a.matchDb(),1)<<" dB | Peak-limited suggestion "<<juce::String(a.safeMatchDb(),1)<<" dB";
   else text<<"Matching unavailable until a non-overloaded signal is measured.";return text;
  },[safe,slot,valid](int op,float db){
   if(!valid()||!safe->mixEditable())throw std::runtime_error("Plugin/session changed or recording active");
   const juce::ScopedLock l(safe->lock);if(safe->transport)throw std::runtime_error("Stop playback before changing audition mode");
   auto& a=slot->audition;if(op==3&&!a.measurable())throw std::runtime_error("Measure processed signal first");
   if(op==0){a={};return;}
   safe->eachSlot([&](Slot& other,bool){if(&other!=slot)other.audition={};});
   a.enabled=true;if(op==1){a.bypass=false;a.setTrim(0);a.clearMeters();}else if(op==2)a.bypass=true;else if(op==3){a.bypass=false;a.setTrim(a.safeMatchDb());}else if(op==4){a.bypass=false;a.setTrim(db);}
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION level-matched effect audition";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 int deferredCount(){int count=0;eachSlot([&](Slot& sl,bool){if(sl.deferred)++count;});return count;}
 void openSafeRack(){
  if(!mixEditable()&&(printing||captureActive.load()||loadingPlugin)){setInfo("Stop recording or plugin loading first.");return;}
  chooser=std::make_unique<juce::FileChooser>("Open trusted native rack — defer all plugins",juce::File(),"*.orion-rack");auto safe=juce::Component::SafePointer<Player>(this);
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe||!f.getResult().existsAsFile())return;try{safe->restoreRack(f.getResult(),true);}catch(const std::exception& e){safe->setInfo("Safe rack restore failed: "+juce::String(e.what()));}});
 }
 orion::PatchSnapshot patchSnapshot(){
  const juce::ScopedLock l(lock);if(!mixEditable()||transport||countIn.active||reviewPlaying)throw std::runtime_error("Stop transport before inspecting routing");
  orion::PatchSnapshot p;p.room=room.enabled;p.tape=tape.enabled;p.dependencies=instrumentRoutes();
  auto describe=[&](const Slot& s){orion::PatchSlot r;r.name=s.description.name.toStdString();r.state=s.deferred?orion::PatchState::Deferred:!s.instance?orion::PatchState::Empty:s.ready?orion::PatchState::Ready:orion::PatchState::Unavailable;r.latency=slotLatency(s);
   if(s.ready&&s.instance){r.keyChannels=s.instance->getTotalNumInputChannels()-2;for(int j=0;j<std::min(8,s.instance->getBusCount(false));j++)r.buses[j]=s.instance->getChannelCountOfBus(false,j);}return r;};
  for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];orion::PatchChannel ch;ch.name=i<trackNames.size()?trackNames[i]:"";ch.committed=c.committed;ch.group=c.group;ch.send=c.mix.send;ch.outputs=c.outputs;ch.keys=c.sidechains;
   ch.hasTake=std::any_of(audioClips.begin(),audioClips.end(),[&](auto& a){return a.spec.track==int(i)&&a.spec.take&&a.spec.active;});
   for(int k=0;k<4;k++){ch.instruments[k]=describe(instrumentSlot(c,k));ch.recording[k]=describe(c.rec[k]);}for(int k=0;k<2;k++)ch.mix[k]=describe(c.fx[k]);p.channels.push_back(std::move(ch));}
  for(int g=0;g<4;g++){p.groupNames[g]=groups[g].settings.name;for(int k=0;k<2;k++)p.groupFx[g][k]=describe(groups[g].fx[k]);}
  for(int k=0;k<2;k++)p.master[k]=describe(masterFx[k]);
  try{std::array<int,16> rec{},fx{};int m=0;if(readLatencies(rec,fx,m))p.totalLatency=orion::planMixTiming(int(session.tracks.size()),rec,fx,m).final.total();}catch(...){}
  return p;
 }
 Slot* effectAt(orion::InsertAddress a){
  if(a.id>=20&&a.id<28)return &groups[(a.id-20)/2].fx[(a.id-20)%2];
  if(a.id>=4&&a.id<=5)return &masterFx[a.id-4];
  if(a.id>=2&&a.id<=3)return &channels[a.track].fx[a.id-2];
  return &channels[a.track].rec[a.id-6];
 }
 bool insertHasKey(orion::InsertAddress a)const{return a.track>=0&&a.id>=2&&a.id<=3&&channels[a.track].sidechains[a.id-2].source>=0;}
 void transferInsert(orion::InsertAddress sourceAddr,orion::InsertAddress destAddr,bool move,bool copyAutomation){
  if(!mixEditable())throw std::runtime_error("Stop recording or plugin loading first");
  auto* source=effectAt(sourceAddr);auto* dest=effectAt(destAddr);
  juce::MemoryBlock state;juce::PluginDescription desc;std::vector<orion::ParameterLane> automation;orion::PluginAB comparison;float wet=1.f;double rate=0;int block=0;
  {
   const juce::ScopedLock l(lock);if(transport||countIn.active||reviewPlaying)throw std::runtime_error("Stop transport before transferring equipment");
   if(!source->ready||!source->instance||source->deferred)throw std::runtime_error("Source effect unavailable");
   orion::validateInsertTransfer(sourceAddr,destAddr,bool(dest->instance)||bool(dest->deferred),insertHasKey(destAddr),move,insertHasKey(sourceAddr));
   if(move){editorWindow.reset();resetLocked();std::swap(*source,*dest);source->audition={};dest->audition={};++pluginRevision;}
   else{resetLocked();source->instance->getStateInformation(state);if(state.getSize()>orion::pluginRawStateLimit)throw std::runtime_error("Plugin state exceeds 6 MiB");desc=source->description;wet=source->wet;comparison=source->comparison;if(copyAutomation)automation=source->automation;rate=sampleRate;block=maxBlock;}
  }
  if(!move){
   auto file=juce::File(desc.fileOrIdentifier);if(!file.exists())throw std::runtime_error("Plugin bundle missing; original retained");auto key=libraryKey(file);beginLibraryLoad(key);
   Slot staged;
   try{
    juce::String error;auto instance=formats.createPluginInstance(desc,rate,block,error);if(!instance)throw std::runtime_error("Cannot create independent effect: "+error.toStdString());
    {const juce::ScopedLock l(lock);if(rate!=sampleRate||block!=maxBlock)throw std::runtime_error("Audio device changed; retry");
     if(!configurePlugin(*instance,false))throw std::runtime_error("Unsupported effect bus layout");
     if(state.getSize())instance->setStateInformation(state.getData(),int(state.getSize()));
     if(instance->getTotalNumInputChannels()<2||instance->getTotalNumInputChannels()>4||instance->getTotalNumOutputChannels()!=2||instance->getLatencySamples()<0||instance->getLatencySamples()>orion::maxCompensation)throw std::runtime_error("Restored effect layout or latency unsupported");
     for(auto& lane:automation)if(!parameterMatches(*instance,lane))throw std::runtime_error("Plugin parameter identity changed");
     staged.description=desc;staged.wet=wet;staged.automation=std::move(automation);staged.comparison=std::move(comparison);staged.instance=std::move(instance);staged.ready=true;
     orion::validateInsertTransfer(sourceAddr,destAddr,bool(dest->instance)||bool(dest->deferred),insertHasKey(destAddr),false,false);
     std::swap(*dest,staged);++pluginRevision;
    }
   }catch(const std::exception& e){finishLibraryLoad(key,orion::PluginResult::Failed,juce::String(e.what()));throw;}
   catch(...){finishLibraryLoad(key,orion::PluginResult::Failed,"Unexpected exception while copying effect");throw std::runtime_error("Effect copy failed");}
   finishLibraryLoad(key,orion::PluginResult::Ready,"Independent effect copy prepared");
  }
  refreshMixer();setInfo(move?"Insert moved; restart playback.":"Independent effect copied; restart playback. Sidechain routing not copied.");
 }
 void showInsertTransfer(){
  if(!mixEditable()||selectedLayer()>=0||!selectedSlot()||!selectedSlot()->ready||!selectedSlot()->instance){setInfo("Select an available effect insert.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto pr=pluginRevision;auto source=orion::canonicalInsert(chosenTrack,slotChoice.getSelectedId(),int(session.tracks.size()));
  std::vector<orion::InsertAddress> choices;juce::StringArray names;
  {const juce::ScopedLock l(lock);auto add=[&](int track,int id,juce::String name){auto a=orion::canonicalInsert(track,id,int(session.tracks.size()));auto* dest=effectAt(a);if(!orion::sameInsert(a,source)&&!dest->instance&&!dest->deferred&&!insertHasKey(a)){choices.push_back(a);names.add(name);}};
   for(int i=0;i<int(session.tracks.size());i++){auto name="Track "+juce::String(i+1)+(i<int(trackNames.size())?" / "+juce::String(trackNames[i]):"");for(int k=0;k<4;k++)add(i,6+k,name+" | Recording "+juce::String(k+1));for(int k=0;k<2;k++)add(i,2+k,name+" | Mix "+juce::String(k+1));}
   for(int g=0;g<4;g++)for(int k=0;k<2;k++)add(0,20+g*2+k,"Group "+juce::String(g+1)+" | FX "+juce::String(k+1));
   for(int k=0;k<2;k++)add(0,4+k,"Master | FX "+juce::String(k+1));}
  struct Panel final:juce::Component{
   juce::Label title,detail,status;juce::ComboBox destination;juce::ToggleButton automation{"Copy parameter automation (same arrangement)"};
   juce::TextButton copy{"Copy to empty insert"},move{"Move to empty insert"};std::function<void(size_t,bool,bool)> action;
   Panel(juce::String name,const juce::StringArray& choices,bool sourceKey,std::function<void(size_t,bool,bool)> a):action(std::move(a)){
    for(auto* c:std::array<juce::Component*,7>{&title,&detail,&status,&destination,&automation,&copy,&move})addAndMakeVisible(*c);
    title.setText("Source: "+name,juce::dontSendNotification);detail.setText(sourceKey?"Source has an external sidechain. Copy is allowed; clear the key before moving.":"Copy creates a separate instance. Move retains the existing instance and automation.",juce::dontSendNotification);
    destination.addItemList(choices,1);if(choices.size())destination.setSelectedId(1);copy.setEnabled(choices.size()>0);move.setEnabled(choices.size()>0&&!sourceKey);
    copy.onClick=[this]{run(false);};move.onClick=[this]{run(true);};setSize(840,230);
   }
   void run(bool transfer){try{if(destination.getSelectedId()<1)throw std::runtime_error("Choose a destination");action(size_t(destination.getSelectedId()-1),transfer,automation.getToggleState());copy.setEnabled(false);move.setEnabled(false);status.setText("Transfer complete. Reopen to transfer another effect.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void resized()override{auto r=getLocalBounds().reduced(12);title.setBounds(r.removeFromTop(32));detail.setBounds(r.removeFromTop(34));destination.setBounds(r.removeFromTop(36));automation.setBounds(r.removeFromTop(32));auto row=r.removeFromTop(40);copy.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));move.setBounds(row.reduced(2));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>(selectedSlot()->description.name,names,insertHasKey(source),[safe,rev,pr,source,choices](size_t index,bool move,bool automation){if(!safe||!safe->mixEditable()||safe->clipRevision!=rev||safe->pluginRevision!=pr||index>=choices.size())throw std::runtime_error("Session or rack changed; reopen transfer");safe->transferInsert(source,choices[index],move,automation);});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION transfer equipment";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showInsertChain(){
  if(!mixEditable()||selectedLayer()>=0||!selectedSlot()){setInfo("Select a recording, mix, group or master insert.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto pr=std::make_shared<uint64_t>(pluginRevision);auto slotId=std::make_shared<int>(slotChoice.getSelectedId());int track=chosenTrack;
  auto valid=[safe,rev,pr,slotId,track]{if(!safe||!safe->mixEditable()||safe->clipRevision!=rev||safe->pluginRevision!=*pr||safe->chosenTrack!=track||safe->slotChoice.getSelectedId()!=*slotId)throw std::runtime_error("Session or insert selection changed; reopen chain");};
  struct Panel final:juce::Component{
   juce::Label title,status;juce::Slider wet;juce::TextButton apply{"Apply blend"},dry{"0% / dry"},full{"100% / wet"},up{"Move earlier"},down{"Move later"};
   std::function<std::pair<juce::String,float>()> read;std::function<void(int,float)> run;
   Panel(std::function<std::pair<juce::String,float>()> r,std::function<void(int,float)> fn):read(std::move(r)),run(std::move(fn)){
    for(auto* c:std::array<juce::Component*,8>{&title,&status,&wet,&apply,&dry,&full,&up,&down})addAndMakeVisible(*c);
    wet.setRange(0,100,1);wet.setSliderStyle(juce::Slider::LinearHorizontal);wet.setTextBoxStyle(juce::Slider::TextBoxRight,false,90,24);wet.setTextValueSuffix(" % wet");
    apply.onClick=[this]{act(0,float(wet.getValue()/100));};dry.onClick=[this]{act(0,0);};full.onClick=[this]{act(0,1);};up.onClick=[this]{act(-1,0);};down.onClick=[this]{act(1,0);};refresh();setSize(720,225);
   }
   void refresh(){auto value=read();title.setText(value.first,juce::dontSendNotification);wet.setValue(value.second*100,juce::dontSendNotification);}
   void act(int move,float value){try{run(move,value);refresh();status.setText("Updated. Restart playback; blend is included in saved projects and recordings.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void resized()override{auto r=getLocalBounds().reduced(12);title.setBounds(r.removeFromTop(38));wet.setBounds(r.removeFromTop(40));auto row=r.removeFromTop(40);int left=3;for(auto* b:{&apply,&dry,&full})b->setBounds(row.removeFromLeft(row.getWidth()/left--).reduced(2));row=r.removeFromTop(40);up.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));down.setBounds(row.reduced(2));status.setBounds(r);}
  };
  try{
   auto panel=std::make_unique<Panel>([safe,valid](){valid();const juce::ScopedLock l(safe->lock);auto* sl=safe->selectedSlot();return std::make_pair(safe->slotChoice.getText()+" | "+(sl->deferred?juce::String("Deferred"):sl->instance?sl->description.name:juce::String("Empty")),sl->wet);},[safe,valid,pr,slotId,track](int move,float wet){
    valid();orion::validateInsertWet(wet);safe->editorWindow.reset();
    {const juce::ScopedLock l(safe->lock);if(safe->transport||safe->countIn.active||safe->reviewPlaying)throw std::runtime_error("Stop transport before editing inserts");
     auto* source=safe->selectedSlot();if(!source||!source->ready||!source->instance||source->deferred)throw std::runtime_error("Select an available effect");
     if(!move){safe->resetLocked();source->wet=wet;source->audition={};}
     else{int id=*slotId,next=orion::adjacentInsert(id,move);Slot* dest=nullptr;if(id>=6&&id<=9)dest=&safe->channels[track].rec[next-6];else if(id>=2&&id<=3)dest=&safe->channels[track].fx[next-2];else if(id>=4&&id<=5)dest=&safe->masterFx[next-4];else dest=&safe->groups[(next-20)/2].fx[(next-20)%2];
      if(dest->deferred||(dest->instance&&!dest->ready))throw std::runtime_error("Resolve unavailable destination insert first");
      safe->resetLocked();std::swap(*source,*dest);source->audition={};dest->audition={};if(id>=2&&id<=3)std::swap(safe->channels[track].sidechains[id-2],safe->channels[track].sidechains[next-2]);*slotId=next;safe->slotChoice.setSelectedId(next,juce::dontSendNotification);
     }
     *pr=++safe->pluginRevision;
    }safe->refreshMixer();
   });
   juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION modular insert chain";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
  }catch(const std::exception& e){setInfo(juce::String(e.what()));}
 }
 void showPatchbay(){
  if(!mixEditable()){setInfo("Stop recording or plugin loading first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto pr=pluginRevision;
  try{
   struct Panel final:juce::Component{
    orion::PatchSnapshot p;juce::ComboBox track,slot;juce::TextEditor routes;juce::Label header,status;
    juce::TextButton refresh{"Refresh"},library{"Plugin library"},editor{"Plugin editor"},outputs{"Mic outputs"},layers{"Layer settings"},room{"Live room"},bleed{"Bleed"},mic{"Mic locker"},sound{"Soundcheck"},tape{"Tape"},key{"Sidechain"},groups{"Group buses"},control{"Control room"};
    std::function<orion::PatchSnapshot()> fetch;std::function<void(int,int,int)> action;
    Panel(orion::PatchSnapshot data,int selected,std::function<orion::PatchSnapshot()> f,std::function<void(int,int,int)> a):p(std::move(data)),fetch(std::move(f)),action(std::move(a)){
     for(auto* c:std::array<juce::Component*,18>{&track,&slot,&routes,&header,&status,&refresh,&library,&editor,&outputs,&layers,&room,&bleed,&mic,&sound,&tape,&key,&groups,&control})addAndMakeVisible(*c);
     for(int i=0;i<int(p.channels.size());i++)track.addItem(juce::String(orion::patchName(p,i)),i+1);track.setSelectedId(selected+1,juce::dontSendNotification);
     for(int k=0;k<4;k++)slot.addItem("Instrument "+juce::String(k+1),k?9+k:1);for(int k=0;k<4;k++)slot.addItem("Recording insert "+juce::String(k+1),6+k);for(int k=0;k<2;k++)slot.addItem("Mix insert "+juce::String(k+1),2+k);for(int g=0;g<4;g++)for(int k=0;k<2;k++)slot.addItem("Group "+juce::String(g+1)+" FX "+juce::String(k+1),20+2*g+k);for(int k=0;k<2;k++)slot.addItem("Master FX "+juce::String(k+1),4+k);slot.setSelectedId(1);
     header.setText("STUDIO PATCHBAY | Fixed signal stages; route through validated equipment controls.",juce::dontSendNotification);routes.setMultiLine(true);routes.setReadOnly(true);routes.setScrollbarsShown(true);
     track.onChange=[this]{describe();};refresh.onClick=[this]{try{p=fetch();describe();status.setText("Routing refreshed.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
     std::array<juce::TextButton*,12> buttons{&library,&editor,&outputs,&layers,&room,&bleed,&mic,&sound,&tape,&key,&groups,&control};
     for(size_t i=0;i<buttons.size();i++)buttons[i]->onClick=[this,i]{try{action(int(i),track.getSelectedId()-1,slot.getSelectedId());status.setText("After editing, close the equipment dialog and refresh routing.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
     setSize(1050,760);describe();
    }
    juce::String label(const orion::PatchSlot& s)const{
     if(s.state==orion::PatchState::Empty)return "Empty";return juce::String(s.name)+(s.state==orion::PatchState::Deferred?" [deferred]":s.state==orion::PatchState::Unavailable?" [unavailable]":" ["+juce::String(s.latency)+" samples]");
    }
    void describe(){
     int i=track.getSelectedId()-1;if(i<0||i>=int(p.channels.size()))return;auto& c=p.channels[i];juce::String r;
     r<<juce::String(orion::patchName(p,i))<<(c.committed?" | COMMITTED TAKE (live recording chain bypassed)":" | LIVE SOURCE")<<"\n\n";
     for(int k=0;k<4;k++){auto& sl=c.instruments[k];r<<"Instrument "<<k+1<<": "<<label(sl)<<"\n";if(sl.state==orion::PatchState::Ready)for(int b=0;b<8;b++){int dest=orion::outputTarget(c.outputs[k][b],i);if(dest==-1)continue;r<<"   Output "<<b+1<<" ("<<sl.buses[b]<<" ch) -> "<<juce::String(orion::patchName(p,dest))<<" | gain "<<juce::String(c.outputs[k][b].gain,2)<<"\n";}}
     r<<"\nRECORDING INSERTS (before tape and wet capture)\n";for(int k=0;k<4;k++)r<<k+1<<" | "<<label(c.recording[k])<<"\n";
     r<<"\nMIX INSERTS (after clip sum / immutable sidechain key)\n";for(int k=0;k<2;k++){r<<k+1<<" | "<<label(c.mix[k]);if(c.keys[k].source>=0)r<<" | key <- "<<juce::String(orion::patchName(p,c.keys[k].source));r<<"\n";}
     r<<"\nOUTPUT: ";if(c.group>=0&&c.group<4){r<<"Group "<<c.group+1<<" / "<<juce::String(p.groupNames[c.group])<<"\n";for(int k=0;k<2;k++)r<<"   "<<label(p.groupFx[c.group][k])<<"\n";}else r<<"Direct to master\n";r<<"Parallel delay send: "<<juce::String(c.send,2)<<"\nMaster inserts: "<<label(p.master[0])<<" -> "<<label(p.master[1])<<"\n";
     r<<"\nRECORDING DEPENDENCIES (configured; committed channels may suppress live paths)\n";bool any=false;for(int j=0;j<int(p.channels.size());j++)if(j!=i){if(p.dependencies[i][j]){r<<" -> "<<juce::String(orion::patchName(p,j))<<"\n";any=true;}if(p.dependencies[j][i]){r<<" <- "<<juce::String(orion::patchName(p,j))<<"\n";any=true;}}if(!any)r<<"No linked recording channels\n";
     auto warnings=orion::patchWarnings(p);r<<"\nSESSION ROUTING CHECK | "<<int(warnings.size())<<" issue(s)\n";for(auto& w:warnings)r<<" - "<<juce::String(w)<<"\n";r<<"Calculated latency: "<<(p.totalLatency<0?juce::String("Unavailable"):juce::String(p.totalLatency)+" samples")<<"\n";routes.setText(r,false);repaint();
    }
    void paint(juce::Graphics& g)override{
     g.fillAll(juce::Colour(0xff181e1c));int i=track.getSelectedId()-1;if(i<0||i>=int(p.channels.size()))return;auto& c=p.channels[i];auto area=getLocalBounds().reduced(12).withTrimmedTop(78).removeFromTop(120);
     const std::array<juce::String,6> labels{c.committed?"Archived take":"Instrument layers / routing",c.committed?"Recording bypassed":"Dry tap / room / mic",c.committed?"Recording bypassed":"Preamp / rec inserts / tape","Wet tap / clips / key","Mix inserts / fader","Group / master / monitor"};
     int w=area.getWidth()/6;g.setFont(juce::FontOptions(13.f));for(size_t j=0;j<labels.size();j++){auto box=area.removeFromLeft(w).reduced(6,22);g.setColour(juce::Colour(j<3&&c.committed?0xff343a36:0xff40574b));g.fillRoundedRectangle(box.toFloat(),5);g.setColour(juce::Colours::white);g.drawFittedText(labels[j],box.reduced(5),juce::Justification::centred,3);if(j+1<labels.size()){g.setColour(juce::Colour(0xffb8a572));g.drawArrow({float(box.getRight()),float(box.getCentreY()),float(box.getRight()+12),float(box.getCentreY())},1.5f,5.f,5.f);}}
    }
    void resized()override{auto r=getLocalBounds().reduced(12);header.setBounds(r.removeFromTop(32));auto a=r.removeFromTop(38);track.setBounds(a.removeFromLeft(a.getWidth()/2).reduced(2));slot.setBounds(a.removeFromLeft(a.getWidth()*3/4).reduced(2));refresh.setBounds(a.reduced(2));r.removeFromTop(120);status.setBounds(r.removeFromBottom(32));std::array<juce::TextButton*,12> b{&library,&editor,&outputs,&layers,&room,&bleed,&mic,&sound,&tape,&key,&groups,&control};for(int k=0;k<2;k++){auto row=r.removeFromBottom(38);for(int j=0;j<6;j++)b[k*6+j]->setBounds(row.removeFromLeft(row.getWidth()/(6-j)).reduced(2));}routes.setBounds(r.reduced(2));}
   };
   auto valid=[safe,rev,pr]{if(!safe||safe->clipRevision!=rev||safe->pluginRevision!=pr||!safe->mixEditable())throw std::runtime_error("Session or plugin rack changed; reopen patchbay");};
   auto panel=std::make_unique<Panel>(patchSnapshot(),chosenTrack,[safe,valid]{valid();return safe->patchSnapshot();},[safe,valid](int op,int track,int slot){
    valid();{const juce::ScopedLock l(safe->lock);if(safe->transport||safe->countIn.active||safe->reviewPlaying)throw std::runtime_error("Stop transport before routing edits");}
    if(track<0||track>=int(safe->session.tracks.size()))throw std::runtime_error("Invalid track");
    safe->chosenTrack=track;safe->trackChoice.setSelectedId(track+1,juce::dontSendNotification);safe->slotChoice.setSelectedId(slot,juce::dontSendNotification);safe->refreshMixer();
    switch(op){case 0:safe->showPluginLibrary();break;case 1:safe->pluginUI.triggerClick();break;case 2:safe->showOutputSettings();break;case 3:safe->showLayerSettings();break;case 4:safe->showRoom();break;case 5:safe->showBleed();break;case 6:safe->showMicrophones();break;case 7:safe->showSoundcheck();break;case 8:safe->showTape();break;case 9:safe->showSidechain();break;case 10:safe->showGroups();break;case 11:safe->showControlRoom();break;}
   });
   juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION studio patchbay";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
  }catch(const std::exception& e){setInfo(juce::String(e.what()));}
 }
 void showRecallReport(){
  if(!updateIdle()||saveHold()||scanActive){setInfo("Stop active work before inspecting recall.");return;}
  struct Asset{std::string path;juce::String role;};std::vector<Asset> assets;juce::String plugs;int ready=0,deferred=0,unavailable=0;orion::HardwarePreflight hw;
  bool haveSession=false;int inputs=0;
  {const juce::ScopedLock l(lock);haveSession=loaded;inputs=inputChannels;
   if(loaded){
    auto list=[&](Slot& sl,const juce::String& label){auto state=orion::recallItem(bool(sl.instance),bool(sl.deferred),sl.ready);using I=orion::RecallItem;if(state==I::Empty)return;if(state==I::Ready)++ready;else if(state==I::Deferred)++deferred;else ++unavailable;
     plugs<<label<<" | "<<sl.description.name<<" | "<<(state==I::Ready?"READY (state not compared)":state==I::Deferred?"DEFERRED":"UNAVAILABLE")<<"\n";if(state==I::Deferred)plugs<<"  "<<sl.deferReason<<"\n";plugs<<"  "<<sl.description.fileOrIdentifier<<"\n";};
    for(size_t i=0;i<session.tracks.size();++i){auto prefix="Track "+juce::String(int(i+1))+" "+(i<trackNames.size()?juce::String(trackNames[i]):juce::String());auto& c=channels[i];for(int k=0;k<4;++k){list(instrumentSlot(c,k),prefix+" instrument "+juce::String(k+1));list(c.rec[k],prefix+" recording insert "+juce::String(k+1));}for(int k=0;k<2;++k)list(c.fx[k],prefix+" mix FX "+juce::String(k+1));}
    for(int k=0;k<2;++k){list(masterFx[k],"Master FX "+juce::String(k+1));for(int g=0;g<4;++g)list(groups[g].fx[k],"Group "+juce::String(g+1)+" FX "+juce::String(k+1));}
    for(auto& c:audioClips){auto role="Track "+juce::String(c.spec.track+1);assets.push_back({c.spec.path,role+" audio"});if(!c.spec.dryPath.empty())assets.push_back({c.spec.dryPath,role+" dry"});}
    for(auto& n:generationHistory.nodes)if(!n.equipmentPath.empty())assets.push_back({n.equipmentPath,"Archived equipment "+juce::String(n.name)});
    hw=currentHardwarePreflight();
   }
  }
  juce::String assetText;int missing=0,present=0;for(auto& a:assets){juce::File f{juce::String(a.path)};bool ok=false;try{ok=f.existsAsFile()&&!std::filesystem::is_symlink(fsPath(f));}catch(...){}if(ok)++present;else ++missing;assetText<<a.role<<" | "<<(ok?"PRESENT (not fingerprint-checked)":"MISSING / UNSAFE")<<"\n  "<<f.getFullPathName()<<"\n";}
  juce::String report;report<<"SESSION RECALL / "<<(haveSession?"native arrangement loaded":"no native arrangement")<<"\n"<<lastFullSave<<"\n"<<sessionChangeText()<<"\n";
  report<<"Source: "<<(recoverySourceFile==juce::File()?"No confirmed source":recoverySourceFile.getFullPathName())<<"\n";
  report<<"Audio: "<<(audioReady()?"approved route":"unavailable / unapproved route")<<" | enabled inputs: "<<inputs<<"\n";
  report<<"External MIDI: "<<hw.liveExternal<<" live route(s) | "<<(hw.missingOutput()?"required output missing":"no missing required output detected")<<"\n";
  if(hw.missingInput())report<<"Configured MIDI input unavailable.\n";
  report<<"Recording folder: "<<(projectRecordingDirectory==juce::File()?"choose destination":projectRecordingDirectory.getFullPathName())<<"\n\n";
  if(recallBlocked())report<<"INCOMPLETE RECALL: reopen the project before playback or full save.\n";
  if(pluginRecoveryPending)report<<"PLUGIN RECOVERY GATE: review Diagnostics before retry.\n";
  report<<"PLUGINS: "<<ready<<" ready / "<<deferred<<" deferred / "<<unavailable<<" unavailable\n"<<plugs<<"\n";
  if(deferred||unavailable)report<<"Restore the intended VST version, then reopen the original project. Deferred states are preserved; do not discard placeholders unless intentional.\n\n";
  report<<"ASSET REFERENCES: "<<present<<" present / "<<missing<<" missing or unsafe\n"<<assetText;
  if(missing)report<<"For a folder project, reopen and choose an alternate asset folder containing exact fingerprint matches. For live clip links use Audio assets.\n";
  report<<"\nPresence is not proof of original contents, successful plugin-state recall, signal or clock lock. This report does not load plugins, change routes, relink or save files.\n";
  auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component{
   juce::TextEditor text;std::array<juce::TextButton,7> buttons;std::function<void(int)> action;
   Panel(juce::String report,bool loaded,std::function<void(int)> fn):action(std::move(fn)){addAndMakeVisible(text);text.setMultiLine(true);text.setReadOnly(true);text.setText(report,false);const char* names[]={"Plugin inventory","Audio assets","Audio device","Hardware MIDI","Diagnostics","Project browser","Copy report"};for(int i=0;i<7;++i){auto& b=buttons[size_t(i)];addAndMakeVisible(b);b.setButtonText(names[i]);b.setEnabled(loaded||i>=2);b.onClick=[this,i]{if(i==6){juce::SystemClipboard::copyTextToClipboard(text.getText());return;}auto callback=action;if(auto* w=findParentComponentOfClass<juce::DialogWindow>()){w->setVisible(false);w->exitModalState(0);}juce::MessageManager::callAsync([callback,i]{callback(i);});};}setSize(940,650);}
   void resized()override{auto r=getLocalBounds().reduced(12);for(int row=1;row>=0;--row){auto line=r.removeFromBottom(38);int start=row*4,n=row?3:4;for(int k=0;k<n;++k)buttons[size_t(start+k)].setBounds(line.removeFromLeft(line.getWidth()/(n-k)).reduced(2));}text.setBounds(r.reduced(2));}
  };
  auto panel=std::make_unique<Panel>(report,haveSession,[safe](int id){if(!safe)return;try{switch(id){case 0:safe->showPluginInventory();break;case 1:safe->showAudioAssets();break;case 2:safe->showAudioDeviceSettings();break;case 3:safe->showHardware();break;case 4:safe->showDiagnostics();break;case 5:
#if ORION_EMBEDDED
   safe->showProjectBrowser();
#else
   safe->setInfo("Project browser requires integrated studio.");
#endif
   break;}}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION / Session recall report";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showPluginInventory(){
  if(!loaded||loadingPlugin){setInfo("Open a session and finish plugin loading first.");return;}
  juce::String report;int active=0,unavailable=0;
  auto list=[&](Slot& sl,juce::String label){if(!sl.instance&&!sl.deferred)return;if(sl.deferred)++unavailable;else ++active;report<<label<<" | "<<sl.description.name<<" | "<<(sl.deferred?"DEFERRED: "+sl.deferReason:sl.ready?juce::String("READY"):juce::String("UNAVAILABLE"))<<"\n"<<sl.description.fileOrIdentifier<<"\n";};
  for(size_t i=0;i<session.tracks.size();i++){auto prefix="Track "+juce::String(int(i+1));auto& c=channels[i];for(int k=0;k<4;k++){list(instrumentSlot(c,k),prefix+" instrument "+juce::String(k+1));list(c.rec[k],prefix+" recording insert "+juce::String(k+1));}for(int k=0;k<2;k++)list(c.fx[k],prefix+" mix FX "+juce::String(k+1));}
  for(int k=0;k<2;k++){list(masterFx[k],"Master FX "+juce::String(k+1));for(int g=0;g<4;g++)list(groups[g].fx[k],"Group "+juce::String(g+1)+" FX "+juce::String(k+1));}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=pluginRevision;auto* slot=selectedSlot();
  struct Panel final:juce::Component{
   juce::TextEditor report;juce::TextButton discard{"Discard selected placeholder"};juce::Label instruction;
   Panel(juce::String text,bool canDiscard,std::function<void()> action){addAndMakeVisible(report);addAndMakeVisible(discard);addAndMakeVisible(instruction);report.setMultiLine(true);report.setReadOnly(true);report.setText(text);discard.setEnabled(canDiscard);discard.onClick=[this,action]{if(discard.getButtonText()!="Confirm discard"){discard.setButtonText("Confirm discard");return;}action();discard.setEnabled(false);};instruction.setText("Save under a new name. Reopen normally to restore installed plugins. Discard requires two clicks.",juce::dontSendNotification);setSize(900,590);}
   void resized()override{auto r=getLocalBounds().reduced(12);instruction.setBounds(r.removeFromTop(34));discard.setBounds(r.removeFromBottom(40).removeFromLeft(300));report.setBounds(r.reduced(0,4));}
  };
  auto panel=std::make_unique<Panel>("Loaded: "+juce::String(active)+" | Deferred: "+juce::String(unavailable)+"\n\n"+report,slot&&bool(slot->deferred),[safe,slot,revision]{if(!safe||!safe->mixEditable()||safe->pluginRevision!=revision||!slot||!slot->deferred)return;const juce::ScopedLock l(safe->lock);safe->resetLocked();slot->deferred.reset();slot->deferReason.clear();++safe->pluginRevision;safe->rebuildLocked();safe->refreshMixer();safe->setInfo("Placeholder discarded; previous saved projects unchanged.");});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION plugin inventory";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showPluginComparison(){
  auto* slot=selectedSlot();if(!mixEditable()||!slot||!slot->ready||!slot->instance){setInfo("Select a ready plugin and stop recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=pluginRevision;auto sessionRevision=clipRevision;auto* instance=slot->instance.get();auto label=slot->instance->getName();
  struct Panel final:juce::Component{
   juce::TextButton storeA{"Store current as A"},storeB{"Store current as B"},recallA{"Recall A"},recallB{"Recall B"},clearA{"Clear A"},clearB{"Clear B"};juce::Label title,detail,status;
   std::function<juce::String(int,int)> action;
   Panel(juce::String n,std::function<juce::String(int,int)> fn):action(std::move(fn)){
    for(auto* c:std::array<juce::Component*,9>{&storeA,&storeB,&recallA,&recallB,&clearA,&clearB,&title,&detail,&status})addAndMakeVisible(*c);
    title.setText(n+" | Opaque VST state comparison",juce::dontSendNotification);storeA.onClick=[this]{run(1,0);};storeB.onClick=[this]{run(1,1);};recallA.onClick=[this]{run(2,0);};recallB.onClick=[this]{run(2,1);};clearA.onClick=[this]{run(3,0);};clearB.onClick=[this]{run(3,1);};
    run(0,0);setSize(680,250);
   }
   void run(int op,int bank){try{detail.setText(action(op,bank),juce::dontSendNotification);status.setText(op==0?"Stop playback; capture A and B, then recall and replay the same passage.":op==1?"State stored. Save project to retain it.":op==2?"State recalled. Play again to audition.":"Stored comparison cleared.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void resized()override{auto r=getLocalBounds().reduced(12);title.setBounds(r.removeFromTop(34));detail.setBounds(r.removeFromTop(34));auto a=r.removeFromTop(42);storeA.setBounds(a.removeFromLeft(260).reduced(2));recallA.setBounds(a.removeFromLeft(195).reduced(2));clearA.setBounds(a.reduced(2));auto b=r.removeFromTop(42);storeB.setBounds(b.removeFromLeft(260).reduced(2));recallB.setBounds(b.removeFromLeft(195).reduced(2));clearB.setBounds(b.reduced(2));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>(label,[safe,slot,instance,revision,sessionRevision](int op,int bank)->juce::String{
   if(!safe||!safe->mixEditable()||safe->pluginRevision!=revision||safe->clipRevision!=sessionRevision||slot->instance.get()!=instance||!slot->ready)throw std::runtime_error("Plugin or session changed; reopen comparison");
   const juce::ScopedLock l(safe->lock);if(safe->transport)throw std::runtime_error("Stop playback before comparing plugin states");
   if(op==1){auto state=captureComparison(*slot->instance);slot->comparison.store(bank,state.toBase64Encoding().toStdString());}
   else if(op==2){safe->editorWindow.reset();safe->recallComparison(*slot,bank);safe->refreshMixer();}
   else if(op==3)slot->comparison.clear(bank);
   auto describe=[&](int i){return slot->comparison.has(i)?juce::String(double(slot->comparison.states[size_t(i)].size())/1048576,2)+" MiB encoded":juce::String("empty");};return "A: "+describe(0)+" | B: "+describe(1);
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION plugin A/B comparison";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showMixHistory(){
  if(!mixEditable()){setInfo("Open a session and finish recording or plugin loading first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=clipRevision;
  struct Panel final:juce::Component{
   juce::TextButton undo{"Undo mix"},redo{"Redo mix"},store{"Store named mix"},recall{"Recall selected"},remove{"Remove snapshot"};juce::ComboBox list;juce::TextEditor name;juce::Label detail,status;
   std::function<std::vector<std::string>(int,int,std::string)> perform;std::function<juce::String()> summary;
   Panel(std::function<std::vector<std::string>(int,int,std::string)> p,std::function<juce::String()> info):perform(std::move(p)),summary(std::move(info)){
    for(auto* c:std::array<juce::Component*,9>{&undo,&redo,&store,&recall,&remove,&list,&name,&detail,&status})addAndMakeVisible(*c);
    name.setTextToShowWhenEmpty("New mix name",juce::Colours::grey);undo.onClick=[this]{run(1);};redo.onClick=[this]{run(2);};store.onClick=[this]{run(3);};recall.onClick=[this]{run(4);};remove.onClick=[this]{run(5);};
    run(0);setSize(720,235);
   }
   void run(int action){try{int selected=list.getSelectedId();auto names=perform(action,selected-1,name.getText().toStdString());list.clear(juce::dontSendNotification);for(size_t i=0;i<names.size();i++)list.addItem(juce::String(names[i]),int(i+1));if(!names.empty())list.setSelectedId(std::clamp(selected,1,int(names.size())),juce::dontSendNotification);detail.setText(summary(),juce::dontSendNotification);status.setText(action?"Operation complete; save project for named snapshots.":"Snapshots include mixer and group settings, not VST states or automation.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void resized()override{auto r=getLocalBounds().reduced(12);detail.setBounds(r.removeFromTop(34));auto buttons=r.removeFromTop(38);undo.setBounds(buttons.removeFromLeft(150).reduced(2));redo.setBounds(buttons.removeFromLeft(150).reduced(2));auto add=r.removeFromTop(38);name.setBounds(add.removeFromLeft(470).reduced(2));store.setBounds(add.reduced(2));auto pick=r.removeFromTop(38);list.setBounds(pick.removeFromLeft(390).reduced(2));recall.setBounds(pick.removeFromLeft(155).reduced(2));remove.setBounds(pick.reduced(2));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>([safe,revision](int action,int selected,std::string name){
   if(!safe||!safe->mixEditable()||safe->clipRevision!=revision)throw std::runtime_error("Session changed; reopen Mix history");
   const juce::ScopedLock l(safe->lock);auto& snapshots=safe->namedMixes;auto& history=safe->mixHistory;
   if(action==1||action==2){auto current=safe->currentMix();orion::MixState next;bool ok=action==1?history.undo(current,next):history.redo(current,next);if(!ok)throw std::runtime_error(action==1?"No earlier mix edit":"No later mix edit");safe->applyMix(next);}
   else if(action==3){auto copy=snapshots;copy.push_back({std::move(name),safe->currentMix()});orion::validateNamedMixes(copy,safe->session.tracks.size());snapshots.swap(copy);}
   else if(action==4||action==5){if(selected<0||selected>=int(snapshots.size()))throw std::runtime_error("Select a named snapshot");if(action==4){safe->recordMixEdit();safe->applyMix(snapshots[size_t(selected)].state);}else snapshots.erase(snapshots.begin()+selected);}
   std::vector<std::string> names;for(auto& m:snapshots)names.push_back(m.name);return names;
  },[safe]()->juce::String{if(!safe)return "Session closed";return "Undo: "+juce::String(int(safe->mixHistory.past.size()))+" | Redo: "+juce::String(int(safe->mixHistory.future.size()))+" | Named mixes: "+juce::String(int(safe->namedMixes.size()))+" / 16";});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION mix history and snapshots";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showAudioAssets(){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Open a session and finish recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=clipRevision;
  struct Panel final:juce::Component{
   juce::ComboBox select;juce::TextEditor inventory;juce::TextButton wet{"Relink audio"},dry{"Link / relink dry"},reveal{"Show file"},recover{"Recover WAVs"},report{"Export inventory"};juce::Label status;
   std::vector<orion::ClipSpec> specs;std::function<void(int,int)> action;std::function<void()> salvage;std::function<void(juce::String)> exportText;
   Panel(std::vector<orion::ClipSpec> clips,std::function<void(int,int)> a,std::function<void()> r,std::function<void(juce::String)> e):specs(std::move(clips)),action(std::move(a)),salvage(std::move(r)),exportText(std::move(e)){
    for(auto* c:std::array<juce::Component*,8>{&select,&inventory,&wet,&dry,&reveal,&recover,&report,&status})addAndMakeVisible(*c);
    inventory.setMultiLine(true);inventory.setReadOnly(true);juce::String text;std::set<std::string> paths;uint64_t bytes=0;int missing=0,pairs=0;
    for(size_t i=0;i<specs.size();i++){auto& c=specs[i];auto name=juce::File(juce::String(c.path)).getFileName();select.addItem("Track "+juce::String(c.track+1)+" | "+name,int(i+1));
     text<<"Track "<<c.track+1<<" | "<<(c.take?(c.active?"SELECTED TAKE":"ARCHIVED TAKE"):"IMPORTED CLIP")<<" | "<<juce::String(c.length,2)<<" s | "<<juce::String(c.date)<<"\n";
     auto add=[&](const std::string& ref,const char* label){juce::File f(juce::String::fromUTF8(ref.c_str()));bool exists=f.existsAsFile();if(paths.insert(ref).second){if(exists)bytes+=uint64_t(f.getSize());else ++missing;}text<<label<<": "<<f.getFullPathName()<<" | "<<(exists?juce::String(double(f.getSize())/1048576,2)+" MiB":"MISSING")<<"\n";};
     add(c.path,"Audio");if(!c.dryPath.empty()){++pairs;add(c.dryPath,"Dry");}if(!c.provenance.empty())text<<"Origin: "<<juce::String(c.provenance)<<"\n";if(!c.batch.empty())text<<"Batch: "<<juce::String(c.batch)<<"\n";text<<"\n";
    }
    inventory.setText("Referenced assets: "+juce::String(int(paths.size()))+" | "+juce::String(double(bytes)/1048576,2)+" MiB | "+juce::String(missing)+" missing | "+juce::String(pairs)+" dry links\n\n"+text);
    if(!specs.empty())select.setSelectedId(1);wet.onClick=[this]{run(0);};dry.onClick=[this]{run(1);};reveal.onClick=[this]{run(2);};recover.onClick=[this]{salvage();};report.onClick=[this]{exportText(inventory.getText());};
    status.setText("Relink checks full length and sample rate. Reopen catalogue after changes.",juce::dontSendNotification);setSize(900,620);
   }
   void run(int mode){if(select.getSelectedId()>0)action(select.getSelectedId()-1,mode);}
   void resized()override{auto r=getLocalBounds().reduced(12);select.setBounds(r.removeFromTop(34));auto buttons=r.removeFromTop(38);for(auto* b:{&wet,&dry,&reveal,&recover,&report})b->setBounds(buttons.removeFromLeft(170).reduced(2));status.setBounds(r.removeFromBottom(32));inventory.setBounds(r.reduced(0,4));}
  };
  auto panel=std::make_unique<Panel>(clipSpecs(),[safe,revision](int i,int mode){
   if(!safe||safe->clipRevision!=revision||safe->printing||safe->captureActive.load()||safe->loadingPlugin||i<0||i>=int(safe->audioClips.size()))return;
   auto spec=safe->audioClips[size_t(i)].spec;auto path=mode==1?spec.dryPath:spec.path;
   if(mode==2){juce::File(juce::String(spec.path)).revealToUser();return;}
   if(mode==1&&!spec.take){safe->setInfo("Dry association requires a performance take.");return;}
   safe->chooser=std::make_unique<juce::FileChooser>(mode==1?"Select matching dry WAV":"Select matching replacement WAV",path.empty()?juce::File():juce::File(juce::String(path)),"*.wav");
   safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,revision,i,mode](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{if(safe->clipRevision!=revision)throw std::runtime_error("Session changed; reopen Audio assets");safe->relinkAsset(size_t(i),mode==1,f.getResult());}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
  },[safe]{if(safe)safe->showRecordingRecovery();},[safe](juce::String report){if(!safe)return;safe->chooser=std::make_unique<juce::FileChooser>("Export audio asset inventory",juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("ORION assets.txt"),"*.txt");safe->chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,report](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;auto file=f.getResult().withFileExtension("txt");if(file.exists()||!file.replaceWithText(report))safe->setInfo("Inventory not written; choose a new filename.");else safe->setInfo("Audio inventory exported.");});});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION audio asset catalogue";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void offerRecordingRecovery(){
  if(recordingRecoveryNoticeShown||!isShowing()||transitionPrompt||!transitionIdle())return;
  recordingRecoveryNoticeShown=true;auto folder=recordingJournalDirectory();if(!folder.isDirectory())return;
  auto journals=folder.findChildFiles(juce::File::findFiles,false,"*.orion-recording");if(journals.isEmpty())return;
  auto safe=juce::Component::SafePointer<Player>(this);auto* dialog=new juce::AlertWindow("Recording recovery available","ORION found "+juce::String(journals.size())+" retained recording journal(s). They may represent interrupted recordings, an active capture in another instance, or completed captures whose journal could not be removed. Close other recording instances before reviewing. Originals are not modified.",juce::MessageBoxIconType::WarningIcon,this);
  transitionPrompt=true;dialog->addButton("Review recordings",1);dialog->addButton("Later",0,juce::KeyPress(juce::KeyPress::escapeKey));
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe](int result){if(!safe)return;safe->transitionPrompt=false;if(result==1)juce::MessageManager::callAsync([safe]{if(safe)safe->showRecordingRecovery();});}),true);
 }
 void showRecordingRecovery(){
  if(!updateIdle()||scanActive||saveHold()||vinylPending){setInfo("Stop studio work before recovering recordings.");return;}
  auto dir=recordingJournalDirectory();if(!dir.isDirectory()){setInfo("No interrupted recording journal directory found.");return;}
  chooser=std::make_unique<juce::FileChooser>("Choose interrupted recording journal (close other ORION instances first)",dir,"*.orion-recording");
  auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){
   if(!safe||!f.getResult().existsAsFile())return;try{
    if(!safe->updateIdle()||safe->scanActive||safe->saveHold()||safe->vinylPending)throw std::runtime_error("Stop studio work before recovery.");
    auto file=f.getResult();if(std::filesystem::is_symlink(recoveryPath(file))||file.getSize()<1||file.getSize()>512*1024)throw std::runtime_error("Invalid or unsafe recovery journal");
    std::ifstream in(recoveryPath(file),std::ios::binary);auto j=orion::readRecordingJournal(in);juce::InterProcessLock recoveryLock("ORION-recording-"+juce::String(j.id));if(!recoveryLock.enter(0))throw std::runtime_error("Recording is still owned by another instance");
    // Copy only; never modify a surviving recording or overwrite a destination.
    auto root=juce::File(juce::String::fromUTF8(j.streams.front().partial.c_str())).getParentDirectory();auto folder=root.getChildFile("Recovered "+juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S")+"-"+juce::Uuid().toString().substring(0,8));
    if(folder.exists()||!folder.createDirectory().wasOk())throw std::runtime_error("Cannot create recovery output folder");
    juce::String report;int recovered=0;uint64_t shortest=j.frames,longest=0;
    for(auto& stream:j.streams){try{
      auto partial=juce::File(juce::String::fromUTF8(stream.partial.c_str()));auto final=juce::File(juce::String::fromUTF8(stream.finalPath.c_str()));
      // A file already promoted before interruption is a candidate only if the
      // persistent staging file is absent. Its original remains untouched.
      if(std::filesystem::is_symlink(recoveryPath(partial)))throw std::runtime_error("Unsafe staging path");bool staged=partial.exists();auto source=staged?partial:final;if(!source.existsAsFile()||std::filesystem::is_symlink(recoveryPath(source)))throw std::runtime_error("Source missing or unsafe");
      std::ifstream input(recoveryPath(source),std::ios::binary);if(!input)throw std::runtime_error("Cannot read surviving WAV");
      auto size=source.getSize();auto modified=source.getLastModificationTime();if(j.direct&&!staged)throw std::runtime_error("Direct capture source missing");auto info=orion::inspectInterruptedWave(input,uint64_t(size),j.rate,j.frames,!staged,j.channels,j.direct);
      if(!info.frames)throw std::runtime_error("No complete audio frames");
      auto target=folder.getChildFile(j.direct?juce::String("Direct capture - RECOVERED.wav"):("Track "+juce::String(stream.track+1).paddedLeft('0',2)+(stream.dry?" - DRY":" - WET")+" - RECOVERED.wav"));juce::TemporaryFile temp(target);
      {std::ofstream out(recoveryPath(temp.getFile()),std::ios::binary|std::ios::trunc);orion::salvageWave(input,out,info);out.close();if(!out||source.getSize()!=size||source.getLastModificationTime()!=modified)throw std::runtime_error("Source changed during recovery");}
      juce::WavAudioFormat format;auto verifyStream=temp.getFile().createInputStream();if(!verifyStream)throw std::runtime_error("Cannot reopen recovered WAV");std::unique_ptr<juce::AudioFormatReader> verify(format.createReaderFor(verifyStream.release(),true));if(!verify||verify->numChannels!=unsigned(j.channels)||verify->sampleRate!=j.rate||uint64_t(verify->lengthInSamples)!=info.frames)throw std::runtime_error("Recovered WAV verification failed");verify.reset();
      if(target.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize recovered WAV");
      ++recovered;shortest=std::min(shortest,info.frames);longest=std::max(longest,info.frames);report<<target.getFileName()<<" | "<<juce::String(double(info.frames)/j.rate,3)<<" s | "<<(j.direct?"available complete frames; intended duration unknown":info.frames==j.frames?"expected length":"partial")<<(j.direct?" | direct capture source":staged?" | journal staging source":" | existing destination candidate; identity unverified")<<"\n";
     }catch(const std::exception& e){report<<"Track "<<stream.track+1<<(stream.dry?" DRY":" WET")<<": "<<juce::String(e.what())<<"\n";}}
    report<<"\nRecovered "<<recovered<<" / "<<int(j.streams.size())<<" streams. Original files and journal retained. Not committed to arrangement.\n";
    if(recovered)report<<"Duration range: "<<juce::String(double(shortest)/j.rate,3)<<" – "<<juce::String(double(longest)/j.rate,3)<<" s.\n";
    auto reportFile=folder.getChildFile("Recovery report.txt");if(!reportFile.replaceWithText(report))report<<"\nWarning: recovery report could not be saved; original files retained.\n";
    safe->setInfo("Recovered "+juce::String(recovered)+" WAVs; inspect "+folder.getFullPathName());
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,"ORION recording recovery",report+"\n"+folder.getFullPathName());
   }catch(const std::exception& e){safe->setInfo("Recovery failed: "+juce::String(e.what()));}
  });
 }
 void beginPrintSelection(orion::PrintSelection selection,const juce::File& destination,bool batch,std::shared_ptr<const orion::AudioData> reamp={},int reampTrack=-1,std::string origin={},bool review=false,bool useCountIn=false,std::optional<PunchRequest> punch={},std::array<std::string,16> drySources={}){
  if(!loaded||loadingPlugin||scanActive||captureActive.load()||printing||recallBlocked())throw std::runtime_error("Open an arrangement and stop recording or plugin discovery/loading first.");
  if(!audioReady())throw std::runtime_error("Audio device unavailable or recovery pending");
  if(batch?!destination.isDirectory():destination.exists())throw std::runtime_error("Choose an existing folder or a new WAV filename.");
  const juce::ScopedLock l(lock);if(deferredCount())throw std::runtime_error("Resolve deferred plugins before committing recordings");if(passage.active||rehearsal||reviewPlaying)throw std::runtime_error("Stop rehearsal, passage audition or take review before committing a recording");if(auditionAltersSignal())throw std::runtime_error("Disable effect audition bypass and trim before committing a recording");double sr=sampleRate,seconds=session.bars*16*15.0/session.bpm;
  if(seconds>600)throw std::runtime_error("Print length exceeds ten minutes.");
  auto frames=uint64_t(std::floor(seconds*sr));std::array<bool,16> committed{};for(int i=0;i<16;i++)committed[i]=channels[i].committed;
  orion::validatePrintBatch(selection,clipSpecs());
  auto bytes=orion::validateStreamPrint(selection,committed,instrumentRoutes(),int(session.tracks.size()),frames,audioClips.size());
  if(punch){if(!review||!batch||selection.count()!=1||reamp||punch->base>=audioClips.size()||audioClips.size()+2>orion::clipLimit)throw std::runtime_error("Invalid punch recording or insufficient clip capacity");auto& base=audioClips[punch->base];if(!selection.tracks[base.spec.track]||!orion::fullPunchTake(base,sr,frames))throw std::runtime_error("Base take must be isolated, untrimmed and match the current device rate and arrangement");orion::validateReampRoute(base.spec.track,int(session.tracks.size()),instrumentRoutes());orion::punchFrames(punch->range,session.bars*16,session.bpm,sr,frames);verifyDiskClip(base);bytes+=frames*6+4096;}
  bool groupReamp=std::any_of(drySources.begin(),drySources.end(),[](auto& path){return !path.empty();});
  requireInternalPrint(bool(reamp)||groupReamp);
  if(groupReamp){if(reamp||punch||!batch||!review||!selection.dry)throw std::runtime_error("Batch reamp requires review-first dry/wet recording");orion::validateBatchReamp(selection,drySources,committed,instrumentRoutes(),int(session.tracks.size()),frames,audioClips.size());}
  if(reamp){orion::validateReampRoute(reampTrack,int(session.tracks.size()),instrumentRoutes());if(selection.count()!=1||!selection.tracks[reampTrack]||selection.dry||reamp->rate!=sr||reamp->left.size()!=frames||reamp->right.size()!=frames)throw std::runtime_error("Reamp WAV must match arrangement length and device sample rate.");}
  if(reamp&&reamp->bytes()>orion::clipMemoryLimit-clipBytes(audioClips))throw std::runtime_error("Reamp source exceeds remaining decoded memory");
  if(selection.dry&&!batch)throw std::runtime_error("Dry/wet print requires a take folder.");
  if(!batch&&selection.count()!=1)throw std::runtime_error("Single-file recording requires one track.");
  auto volume=batch?destination:destination.getParentDirectory();if(volume.getBytesFreeOnVolume()>=0&&uint64_t(volume.getBytesFreeOnVolume())<bytes)throw std::runtime_error("Not enough free disk space.");
  resetLocked();auto job=std::make_unique<PrintJob>();job->rate=sr;job->review=review;job->punch=punch;job->origin=std::move(origin);job->reampData=std::move(reamp);job->reampTrack=reampTrack;job->batchReamp=groupReamp;job->reampPaths=std::move(drySources);job->reampFrames=frames;
  if(groupReamp)for(int i=0;i<int(session.tracks.size());i++)if(selection.tracks[i]){auto reader=openWave(juce::File(juce::String(job->reampPaths[i])));if(reader->sampleRate!=sr||uint64_t(reader->lengthInSamples)!=frames||reader->numChannels!=2)throw std::runtime_error("Dry WAV must be stereo and match device rate and arrangement length");orion::ClipSpec spec;spec.offset=0;spec.length=double(frames)/sr;job->reampReaders[i]=std::make_unique<WaveReadAhead>(readThread,std::move(reader),spec);}
  if(batch)job->folder=destination.getChildFile("ORION Take "+juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S")+"-"+juce::Uuid().toString().substring(0,8));
  if(batch){if(job->folder.exists()||!job->folder.createDirectory().wasOk())throw std::runtime_error("Cannot create new take folder");job->ownsFolder=true;}
  orion::RecordingJournal journal; journal.id=juce::Uuid().toString().toLowerCase().removeCharacters("-").toStdString();journal.date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();journal.rate=uint32_t(sr);journal.frames=frames;
  if(double(journal.rate)!=sr)throw std::runtime_error("Recording recovery requires integer sample rate");
  for(int i=0;i<int(session.tracks.size());i++)if(selection.tracks[i]){
   PrintTrack take;take.track=i;take.file=batch?job->folder.getChildFile("Track "+juce::String(i+1).paddedLeft('0',2)+".wav"):destination;
   take.total=frames;take.wetPartial=take.file.getSiblingFile(juce::String(orion::partialName(journal.id,i,false)));journal.streams.push_back({i,false,take.wetPartial.getFullPathName().toStdString(),take.file.getFullPathName().toStdString()});
    if(selection.dry){take.dryFile=job->folder.getChildFile("Track "+juce::String(i+1).paddedLeft('0',2)+" - DRY.wav");take.dryProgress.total=frames;take.dryPartial=take.dryFile.getSiblingFile(juce::String(orion::partialName(journal.id,i,true)));journal.streams.push_back({i,true,take.dryPartial.getFullPathName().toStdString(),take.dryFile.getFullPathName().toStdString()});}
    job->takes.push_back(std::move(take));
  }
  auto journalDir=recordingJournalDirectory();if(!journalDir.createDirectory().wasOk())throw std::runtime_error("Cannot create recording journal directory");
  job->journalFile=journalDir.getChildFile(juce::String(journal.id)+".orion-recording");if(job->journalFile.exists())throw std::runtime_error("Recording journal already exists");
  {juce::TemporaryFile temp(job->journalFile);std::ofstream out(recoveryPath(temp.getFile()),std::ios::binary|std::ios::trunc);orion::writeRecordingJournal(out,journal);out.close();if(!out||job->journalFile.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot persist recording journal");}
  for(auto& take:job->takes){take.wet=std::make_unique<WaveWriteAhead>(diskThread,take.file,take.wetPartial,sr);if(selection.dry)take.dry=std::make_unique<WaveWriteAhead>(diskThread,take.dryFile,take.dryPartial,sr);}
  if(!startLocked(false))throw std::runtime_error("Unable to start print playback.");for(auto& take:job->takes){take.skip=latencyPlan.instrument[take.track];take.dryProgress.skip=sourceLatency();}
  if(useCountIn){orion::validateClick(clickSettings);countIn.prepare(clickSettings.countInBars,sampleRate,session.bpm);if(countIn.active)transport=false;}
  printDropout=false;printing=std::move(job);printActive=true;setInfo("Printing "+juce::String(int(selection.count()))+" aligned performance tracks before mix inserts. Stop leaves a recoverable partial batch.");
 }
 void beginPrint(const juce::File& file){orion::PrintSelection sel;sel.tracks[chosenTrack]=true;beginPrintSelection(sel,file,false);}
 void createPunchComposite(size_t base,size_t donor,orion::PunchRange range,const juce::File& file){
  if(base>=audioClips.size()||donor>=audioClips.size()||base==donor||file.exists()||audioClips.size()>=orion::clipLimit)throw std::runtime_error("Invalid punch sources or destination");
  auto a=audioClips[base],b=audioClips[donor];double rate=a.diskRate;auto frames=a.diskFrames;
  if(a.spec.track!=b.spec.track||!orion::fullPunchTake(a,rate,frames)||!orion::fullPunchTake(b,rate,frames))throw std::runtime_error("Punch sources must have matching full-length isolated takes");
  auto window=orion::punchFrames(range,session.bars*16,session.bpm,rate,frames);
  auto ar=openWave(juce::File(juce::String(a.spec.path))),br=openWave(juce::File(juce::String(b.spec.path)));
  if(ar->sampleRate!=rate||br->sampleRate!=rate||uint64_t(ar->lengthInSamples)!=frames||uint64_t(br->lengthInSamples)!=frames||ar->numChannels!=2||br->numChannels!=2)throw std::runtime_error("Punch source WAV format changed");
  juce::TemporaryFile temp(file);std::unique_ptr<juce::OutputStream> stream=temp.getFile().createOutputStream();if(!stream)throw std::runtime_error("Cannot create punch WAV");
  juce::WavAudioFormat format;auto writer=format.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));if(!writer)throw std::runtime_error("Cannot create punch writer");
  juce::AudioBuffer<float> left(2,8192),right(2,8192);
  for(uint64_t pos=0;pos<frames;){int n=int(std::min<uint64_t>(8192,frames-pos));if(!ar->read(&left,0,n,juce::int64(pos),true,true)||!br->read(&right,0,n,juce::int64(pos),true,true))throw std::runtime_error("Punch WAV read failed");orion::blendPunchBlock(left.getWritePointer(0),left.getWritePointer(1),right.getReadPointer(0),right.getReadPointer(1),n,pos,window);if(!writer->writeFromAudioSampleBuffer(left,0,n))throw std::runtime_error("Punch WAV write failed");pos+=uint64_t(n);}
  writer.reset();auto verified=std::unique_ptr<juce::AudioFormatReader>(format.createReaderFor(temp.getFile().createInputStream().release(),true));if(!verified||verified->sampleRate!=rate||uint64_t(verified->lengthInSamples)!=frames||verified->numChannels!=2)throw std::runtime_error("Punch output verification failed");verified.reset();
  if(file.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize punch WAV");
  auto clip=a;clip.audio.reset();clip.spec.path=file.getFullPathName().toStdString();clip.spec.active=false;clip.spec.dryPath.clear();clip.spec.rating=0;clip.spec.date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();clip.spec.provenance="Punch: "+juce::File(juce::String(a.spec.path)).getFileName().toStdString()+" + "+juce::File(juce::String(b.spec.path)).getFileName().toStdString();clip.spec.provenance.resize(std::min<size_t>(1024,clip.spec.provenance.size()));clip.spec.comment="Replacement steps "+std::to_string(range.firstStep)+" to "+std::to_string(range.lastStep)+"; crossfade "+std::to_string(range.fade)+" s";clip.validateSource();
  orion::validateClip(clip.spec,int(session.tracks.size()),session.bars*16,session.bpm);
  {const juce::ScopedLock l(lock);audioClips.push_back(std::move(clip));++clipRevision;}appendSessionEvent("Punch composite archived for review; both source takes retained.");setInfo("Punch composite ready for review in Takes / comp. Original and donor retained.");
 }
 void finishPrint(){
  if(!printing)return;
  std::unique_ptr<PrintJob> job;
  {const juce::ScopedTryLock l(lock);if(!l.isLocked()||!printing)return;if(printDropout.exchange(false))printing->failed=true;for(auto& t:printing->takes)if(t.wet->failed.load()||(t.dry&&t.dry->failed.load()))printing->failed=true;if(!printing->ready&&!printing->failed)return;printActive=false;job=std::move(printing);try{resetLocked();}catch(...){job->failed=true;deviceGraphFault=true;transport=false;}}
  if(job->failed){job->takes.clear();setInfo("Print interrupted; no takes committed. Staging files and journal retained. Use Recover WAVs.");return;}
  std::vector<juce::File> created;bool madeFolder=false;
  try{
   madeFolder=job->ownsFolder;for(auto& take:job->takes){take.wet->finalize(take.total,job->rate);if(take.dry)take.dry->finalize(take.dryProgress.total,job->rate);}
   auto replacement=audioClips;std::array<bool,16> previousCommitted{};for(size_t i=0;i<channels.size();++i)previousCommitted[i]=channels[i].committed;orion::PrintSelection selected;for(auto& take:job->takes)selected.tracks[take.track]=true;
   orion::prepareTakeSelection(replacement,selected,job->review);
   auto batchId=job->takes.size()>1?juce::Uuid().toString().toStdString():std::string{};auto date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();
   replacement.reserve(replacement.size()+job->takes.size());
   for(auto& take:job->takes){
    take.wet->promote(take.file);created.push_back(take.file);if(take.dry){take.dry->promote(take.dryFile);created.push_back(take.dryFile);}
    orion::AudioClip clip;clip.spec.track=take.track;clip.spec.path=take.file.getFullPathName().toStdString();clip.spec.length=take.total/job->rate;clip.spec.take=true;clip.spec.active=!job->review;clip.spec.batch=batchId;clip.spec.date=date;clip.spec.provenance=job->batchReamp?("Batch reamp: "+juce::File(juce::String(job->reampPaths[take.track])).getFileName().toStdString()).substr(0,1024):job->reampData?"Reamp: "+job->origin:"Performance print";if(take.dry)clip.spec.dryPath=take.dryFile.getFullPathName().toStdString();clip.diskRate=job->rate;clip.diskFrames=take.total;clip.validateSource();orion::validateClip(clip.spec,int(session.tracks.size()),session.bars*16,session.bpm);replacement.push_back(std::move(clip));
   }
   {const juce::ScopedLock l(lock);audioClips.swap(replacement);if(!job->review)for(auto& take:job->takes)channels[take.track].committed=true;
    try{if(!job->review)rebuildLocked();}catch(...){audioClips.swap(replacement);for(size_t i=0;i<channels.size();++i)channels[i].committed=previousCommitted[i];try{rebuildLocked();}catch(...){deviceGraphFault=true;transport=false;}throw;}++clipRevision;}
   job->ownsFolder=false;bool journalRemoved=job->journalFile.deleteFile();appendSessionEvent(std::string(job->review?"Recorded for review: ":"Committed ")+std::to_string(job->takes.size())+" recording(s).");refreshMixer();setInfo(juce::String(job->review?"Archived for review; activate in Takes / comp: ":"Committed; originals retained: ")+juce::String(int(job->takes.size()))+" tracks. "+(madeFolder?job->folder.getFileName():job->takes.front().file.getFileName())+(journalRemoved?"":" | Warning: completed recovery journal could not be removed."));
   if(job->punch){try{createPunchComposite(job->punch->base,audioClips.size()-1,job->punch->range,job->folder.getChildFile("Punch composite.wav"));}catch(const std::exception& e){setInfo("Donor archived; punch assembly failed: "+juce::String(e.what()));}}
  }catch(const std::exception& e){setInfo("Print not committed; recordings retained for recovery: "+juce::String(e.what()));}
 }
 void switchTake(){
  if(!loaded||loadingPlugin||captureActive.load()||printing)return;
  const juce::ScopedLock l(lock);auto& c=channels[chosenTrack];if(!c.committed&&std::none_of(audioClips.begin(),audioClips.end(),[&](auto& a){return a.spec.take&&a.spec.active&&a.spec.track==chosenTrack;})){setInfo("No printed take on selected channel.");return;}
  auto routes=instrumentRoutes();
  if(!c.committed){for(auto& a:audioClips)if(a.spec.take&&a.spec.active&&a.spec.track==chosenTrack&&!a.spec.batch.empty()){setInfo("Use Takes / comp to activate synchronized takes together.");return;}for(int i=0;i<int(session.tracks.size());i++)if(i!=chosenTrack&&routes[chosenTrack][i]&&!channels[i].committed){setInfo("Print the linked recording destinations together; this source feeds live tracks.");return;}c.committed=true;rebuildLocked();refreshMixer();setInfo("Playing committed audio.");return;}
  std::array<bool,16> restore{};restore[chosenTrack]=true;for(size_t pass=0;pass<session.tracks.size();pass++)for(size_t target=0;target<session.tracks.size();target++)if(restore[target])for(size_t source=0;source<session.tracks.size();source++)if(routes[source][target]&&channels[source].committed)restore[source]=true;
  for(size_t pass=0;pass<session.tracks.size();pass++){for(auto& a:audioClips)if(a.spec.take&&a.spec.active&&restore[a.spec.track]&&!a.spec.batch.empty())for(auto& b:audioClips)if(b.spec.take&&b.spec.active&&b.spec.batch==a.spec.batch)restore[b.spec.track]=true;for(size_t target=0;target<session.tracks.size();target++)if(restore[target])for(size_t source=0;source<session.tracks.size();source++)if(routes[source][target]&&channels[source].committed)restore[source]=true;}int count=0;for(size_t i=0;i<session.tracks.size();i++)if(restore[i]){channels[i].committed=false;++count;}rebuildLocked();refreshMixer();setInfo("Returned "+juce::String(count)+" linked source tracks to live playback; printed takes retained.");
 }
 void activateArchived(size_t index){
  if(index>=audioClips.size()||!audioClips[index].spec.take)throw std::runtime_error("Take unavailable.");
  auto spec=audioClips[index].spec;std::array<bool,16> selected{};selected[spec.track]=true;
  if(!spec.batch.empty())for(auto& a:audioClips)if(a.spec.take&&a.spec.batch==spec.batch)selected[a.spec.track]=true;
  auto routes=instrumentRoutes();for(int i=0;i<int(session.tracks.size());i++)if(selected[i])for(int j=0;j<int(session.tracks.size());j++)if(!selected[j]&&(routes[i][j]||routes[j][i]))throw std::runtime_error("Select a complete linked recording batch.");
  for(auto& a:audioClips)if(a.spec.take&&a.spec.active&&selected[a.spec.track]&&!a.spec.batch.empty())for(auto& p:audioClips)if(p.spec.take&&p.spec.active&&p.spec.batch==a.spec.batch&&!selected[p.spec.track])throw std::runtime_error("Cannot split an existing synchronized take batch.");
  auto next=audioClips;std::array<bool,16> old{};for(int i=0;i<16;i++)old[i]=channels[i].committed;
  for(size_t i=0;i<next.size();i++){auto& a=next[i];if(a.spec.take&&selected[a.spec.track]){bool on=spec.batch.empty()?i==index:a.spec.batch==spec.batch;if(on){a.unloadToDisk();verifyDiskClip(a);a.spec.active=true;}else{a.spec.active=false;a.archive();}}}
  audioClips.swap(next);auto& prev=next;for(int i=0;i<16;i++)if(selected[i])channels[i].committed=true;
  try{rebuildLocked();}catch(...){audioClips.swap(prev);for(int i=0;i<16;i++)channels[i].committed=old[i];try{rebuildLocked();}catch(...){}throw;}++clipRevision;refreshMixer();
 }
 void createComp(size_t base,size_t donor,double start,double end,double fade,const juce::File& file){
  if(base>=audioClips.size()||donor>=audioClips.size()||base==donor||file.exists()||audioClips.size()>=orion::clipLimit)throw std::runtime_error("Invalid comp or no clip capacity.");
  auto a=audioClips[base],b=audioClips[donor];if(!a.spec.take||!b.spec.take||a.spec.track!=b.spec.track||!a.spec.batch.empty()||!b.spec.batch.empty())throw std::runtime_error("Comping currently supports two isolated takes only.");
  size_t used=clipBytes(audioClips);if(!a.resident()){hydrateClip(a,orion::clipMemoryLimit-used);used+=a.residentBytes();}if(!b.resident()){hydrateClip(b,orion::clipMemoryLimit-used);used+=b.residentBytes();}
  auto full=[](const orion::AudioClip& x){return x.spec.step==0&&x.spec.offset==0&&x.spec.fadeIn==0&&x.spec.fadeOut==0&&x.spec.gain==1&&std::abs(x.spec.length-x.audio->seconds())<1e-8;};
  if(!full(a)||!full(b))throw std::runtime_error("Use untrimmed full-length takes for comping.");
  orion::validateReampRoute(a.spec.track,int(session.tracks.size()),instrumentRoutes());
  if(a.audio->bytes()>orion::clipMemoryLimit-used)throw std::runtime_error("Comp exceeds remaining audio memory.");
  auto data=std::make_shared<orion::AudioData>(orion::compPassage(*a.audio,*b.audio,start,end,fade));
  juce::TemporaryFile temp(file);std::unique_ptr<juce::OutputStream> stream=temp.getFile().createOutputStream();if(!stream)throw std::runtime_error("Cannot create comp WAV");
  juce::WavAudioFormat format;auto out=format.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(data->rate).withNumChannels(2).withBitsPerSample(24));if(!out)throw std::runtime_error("Cannot create comp writer");
  float* ptr[]={data->left.data(),data->right.data()};juce::AudioBuffer<float> buffer(ptr,2,int(data->left.size()));if(!out->writeFromAudioSampleBuffer(buffer,0,buffer.getNumSamples()))throw std::runtime_error("Comp write failed");out.reset();
  if(file.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize comp WAV");
  auto clip=a;clip.audio=data;clip.diskRate=0;clip.diskFrames=0;clip.spec.path=file.getFullPathName().toStdString();clip.spec.active=false;clip.spec.dryPath.clear();clip.spec.provenance="Composite: "+juce::File(juce::String(a.spec.path)).getFileName().toStdString()+" + "+juce::File(juce::String(b.spec.path)).getFileName().toStdString();if(clip.spec.provenance.size()>1024)clip.spec.provenance.resize(1024);clip.spec.rating=0;clip.spec.date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();clip.spec.comment="Composite of "+juce::File(juce::String(a.spec.path)).getFileName().toStdString()+" and "+juce::File(juce::String(b.spec.path)).getFileName().toStdString();if(clip.spec.comment.size()>1024)clip.spec.comment.resize(1024);
  bool added=false;try{resetLocked();audioClips.push_back(std::move(clip));added=true;activateArchived(audioClips.size()-1);}catch(...){if(added)audioClips.pop_back();file.deleteFile();throw;}
  appendSessionEvent("Created composite take; original recordings retained.");setInfo("Composite committed; both originals retained.");
 }
 void appendSessionEvent(const std::string& message)noexcept{
  try{if(sessionLog.entries.size()<128)sessionLog.entries.push_back({juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString(),message});}catch(...){}
 }
 void sessionFile(int action){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Finish recording or plugin loading first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;
  if(action==1){
   if(!audioClips.empty()){setInfo("Templates can only be applied to an arrangement without audio clips.");return;}
   chooser=std::make_unique<juce::FileChooser>("Apply trusted studio template by channel position",juce::File(),"*.orion-template");
   chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,rev](const juce::FileChooser& f){if(!safe||!f.getResult().existsAsFile())return;try{
    if(safe->clipRevision!=rev||!safe->audioClips.empty())throw std::runtime_error("Session changed or contains audio clips.");
    auto file=f.getResult();if(file.getSize()<1||uint64_t(file.getSize())>orion::rackMaxBytes)throw std::runtime_error("Invalid template size");juce::MemoryBlock bytes;if(!file.loadFileAsData(bytes))throw std::runtime_error("Cannot read template");
    auto setup=orion::readRack(std::string(static_cast<const char*>(bytes.getData()),bytes.getSize()));auto current=safe->captureRack();auto next=orion::applyStudioTemplate(setup,current);safe->restoreRackData(std::move(next));safe->appendSessionEvent("Applied studio template "+file.getFileName().toStdString());safe->setInfo("Template applied by channel position; composition retained.");
   }catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});return;
  }
  try{
   auto rack=captureRack();std::string data;juce::String extension=action==0?"orion-template":"txt";
   if(action==0)data=orion::writeRack(orion::studioTemplate(std::move(rack)));
   else{data=orion::recordingSheet(rack);data+="\nPLUGIN INVENTORY\n";for(auto& p:rack.plugins){auto xml=juce::parseXML(juce::String::fromUTF8(p.description.data(),int(p.description.size())));juce::PluginDescription desc;data+="Channel "+std::to_string(p.track)+" | slot "+std::to_string(p.slot)+" | "+((xml&&desc.loadFromXml(*xml))?desc.name.toStdString():"Unknown plugin")+"\n";}}
   auto contents=std::make_shared<std::string>(std::move(data));chooser=std::make_unique<juce::FileChooser>(action==0?"Save reusable studio template":"Export recording sheet",juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("ORION studio."+extension),"*."+extension);
   chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,contents,extension](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{auto file=f.getResult().withFileExtension(extension);if(file.exists())throw std::runtime_error("Choose a new filename; existing files are not overwritten.");if(!file.replaceWithData(contents->data(),contents->size()))throw std::runtime_error("Cannot write studio file");safe->setInfo("Saved "+file.getFileName());}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
  }catch(const std::exception& e){setInfo(juce::String(e.what()));}
 }
 static uint64_t midiNowUs() noexcept{return uint64_t(juce::Time::getMillisecondCounterHiRes()*1000.);}
 void resetClockMonitor() noexcept{lastClockUs=0;clockPeriodUs=0;clockPulseCount=0;midiMessageCount=0;}
 void handleIncomingMidiMessage(juce::MidiInput*,const juce::MidiMessage& m) override{
  midiMessageCount.fetch_add(1,std::memory_order_relaxed);if(m.isMidiClock()){auto now=midiNowUs(),last=lastClockUs.exchange(now);auto estimate=last&&now>=last?orion::clockPeriodEstimate(clockPeriodUs.load(),now-last):0;clockPeriodUs=estimate;if(estimate){auto n=clockPulseCount.load();if(n<24)clockPulseCount=n+1;}else clockPulseCount=0;}
  if(m.isMidiStart())incomingTransport.store(1);else if(m.isMidiStop())incomingTransport.store(2);
  if(m.isController())incomingCC.store((m.getChannel()<<16)|(m.getControllerNumber()<<8)|m.getControllerValue());
  if(m.isNoteOnOrOff()||m.isPitchWheel()||m.isAftertouch()||m.isChannelPressure()||(m.isController()&&orion::liveMidiController(m.getControllerNumber())))midiInputQueue.addMessageToQueue(m);
 }
 void panicHardware(){
  {const juce::ScopedLock l(lock);if(writer)recordingFault=true;stopForDeviceFaultLocked();incomingTransport=0;incomingCC=-1;if(externalOut&&midiOutputPresent){externalOut->clearAllPendingMessages();externalOut->sendMessageNow(juce::MidiMessage::midiStop());for(int ch=1;ch<=16;ch++){for(int pedal:{64,66,67})externalOut->sendMessageNow(juce::MidiMessage::controllerEvent(ch,pedal,0));externalOut->sendMessageNow(juce::MidiMessage::allNotesOff(ch));externalOut->sendMessageNow(juce::MidiMessage::controllerEvent(ch,120,0));externalOut->sendMessageNow(juce::MidiMessage::pitchWheel(ch,8192));}}}
  if(captureActive.load())finishRecording();setInfo(externalOut&&midiOutputPresent?"Emergency stop: local transport stopped; MIDI panic sent to connected output on all channels.":"Emergency stop: local transport stopped; no connected MIDI output to receive panic.");
 }
 void stopHardware(){
  hardwareRunning=false;if(!externalOut)return;
  bool any=scheduledClock||std::any_of(outputActive.begin(),outputActive.end(),[](bool v){return v;});
  if(!any)return;externalOut->clearAllPendingMessages();
  if(scheduledClock)externalOut->sendMessageNow(juce::MidiMessage::midiStop());
  for(int ch=1;ch<=16;ch++)if(outputActive[ch]){for(int pedal:{64,66,67})externalOut->sendMessageNow(juce::MidiMessage::controllerEvent(ch,pedal,0));externalOut->sendMessageNow(juce::MidiMessage::allNotesOff(ch));externalOut->sendMessageNow(juce::MidiMessage::pitchWheel(ch,8192));}
  outputActive.fill(false);scheduledClock=false;
 }
 orion::HardwarePreflight currentHardwarePreflight()const noexcept{
  std::array<int,16> routes{};std::array<bool,16> committed{};for(int i=0;i<16;++i){routes[i]=channels[i].midiChannel;committed[i]=channels[i].committed;}
  return orion::hardwarePreflight(routes,committed,int(session.tracks.size()),hardware.clock,bool(externalOut)&&midiOutputPresent,hardware.inputTrack>=0||hardware.transport||hardware.cc>=0,bool(externalIn)&&midiInputPresent);
 }
 void requireInternalPrint(bool dryReamp=false){
  if(currentHardwarePreflight().printOmitsExternal(dryReamp))throw std::runtime_error("External MIDI audio is not captured by performance print. Record the hardware return as a raw WAV, import it, and clear the live external routes or use committed tracks before printing.");
 }
 void refreshMidiPresence(){
  auto now=orion::deviceMillis();if(now<nextMidiPresenceCheck)return;nextMidiPresenceCheck=now+1000;
  auto present=[](const juce::Array<juce::MidiDeviceInfo>& devices,const juce::String& id){return id.isNotEmpty()&&std::any_of(devices.begin(),devices.end(),[&](const auto& dev){return dev.identifier==id;});};
  bool in=inputPort.isNotEmpty()&&present(juce::MidiInput::getAvailableDevices(),inputPort);
  bool out=outputPort.isNotEmpty()&&present(juce::MidiOutput::getAvailableDevices(),outputPort);
  // Require explicit reapply after observed disconnection, even if an identifier returns.
  const juce::ScopedTryLock l(lock);if(!l.isLocked()){nextMidiPresenceCheck=now;return;}
  bool inputWasPresent=midiInputPresent;
  midiInputPresent=midiInputPresent&&in;midiOutputPresent=midiOutputPresent&&out;
  bool liveRoute=hardware.inputTrack>=0&&hardware.inputTrack<int(session.tracks.size())&&!channels[hardware.inputTrack].committed;
  if((inputWasPresent||externalStarted)&&orion::midiInputLossStops(externalStarted,transport||countIn.active,liveRoute,midiInputPresent)){stopForDeviceFaultLocked();incomingTransport=0;incomingCC=-1;setInfo("MIDI input disconnected; playback stopped to release held notes and pedals. Reapply MIDI input.");}
  else if(hardwareRunning.load()&&!midiOutputPresent){stopForDeviceFaultLocked();incomingTransport=0;incomingCC=-1;setInfo("External MIDI output disconnected. Playback stopped; reapply Hardware MIDI before restarting.");}
 }
 void scheduleHardware(){
  if(!externalOut)return;
  std::array<int,16> routes{};std::array<orion::Performer,16> performers{};for(size_t i=0;i<session.tracks.size();i++){if(!channels[i].committed)routes[i]=channels[i].midiChannel;performers[i]=channels[i].performer;}
  auto events=orion::hardwareEvents(session,sampleRate,routes,performers,ensembleSeed,hardware.clock);if(events.empty())return;
  juce::MidiBuffer buffer;buffer.ensureSize(events.size()*16);for(auto& e:events){uint8_t data[]={e.status,e.data1,e.data2};buffer.addEvent(data,e.size,int(e.frame));}
  for(auto ch:routes)if(ch)outputActive[ch]=true;scheduledClock=hardware.clock;hardwareRunning=true;
  externalOut->sendBlockOfMessages(buffer,juce::Time::getMillisecondCounterHiRes()+1,sampleRate);
 }
 void serviceHardware(){
  int cmd=incomingTransport.exchange(0);int cc=incomingCC.load();
  const juce::ScopedTryLock l(lock);if(!l.isLocked()){orion::retryMidiTransport(incomingTransport,cmd);return;}
  if(syncLost.exchange(false)){stopForDeviceFaultLocked();syncNotice=true;incomingCC=-1;return;}if(!transport)stopHardware();
  // Never apply external fader/transport edits to a captured save snapshot.
  // Discard held input instead of replaying it into a newly opened project.
  if(saveHold()||!midiInputPresent||recordingChooserPending){incomingCC.exchange(-1);return;}
  if(hardware.transport&&cmd&&loaded&&!printing&&!loadingPlugin&&!scanActive&&!recordingChooserPending&&!passage.active&&!rehearsal&&!reviewPlaying){if(cmd==1){if(!transport)externalStarted=startLocked();}else resetLocked();}
  if(cc>=0&&loaded&&!printing&&!scanActive&&!loadingPlugin&&!passage.active&&!rehearsal&&!captureActive.load()&&hardware.inputTrack>=0&&hardware.inputTrack<int(session.tracks.size())&&hardware.cc>=0){
   int ch=(cc>>16)&255,num=(cc>>8)&255;int previous=lastAppliedCC;if(cc!=previous&&num==hardware.cc&&(hardware.ccChannel==0||hardware.ccChannel==ch)){channels[hardware.inputTrack].mix.gain=float(cc&127)*1.5f/127.f;lastAppliedCC=cc;if(chosenTrack==hardware.inputTrack)fader.setValue(channels[chosenTrack].mix.gain,juce::dontSendNotification);}
  }
 }
 int lastAppliedCC=-1;
 void configureHardware(const juce::String& in,const juce::String& out,orion::HardwareSettings cfg,int track,int channel){
  if(!mixEditable()||saveHold()||recordingChooserPending||vinylDeskOpen||vinylPending||track<0||track>=int(session.tracks.size()))throw std::runtime_error("Stop active studio work and select a valid MIDI track first.");
  orion::validateHardware(cfg,int(session.tracks.size()));orion::validateMidiChannel(channel);
  for(size_t i=0;i<session.tracks.size();i++)if(int(i)!=track&&channel&&channels[i].midiChannel==channel)throw std::runtime_error("MIDI output channel already assigned to another track.");
  {const juce::ScopedLock l(lock);resetLocked();}
  // Keep the existing port if it is unchanged; stage new devices before replacing old ones.
  std::unique_ptr<juce::MidiInput> newIn;std::unique_ptr<juce::MidiOutput> newOut;
  if((in!=inputPort||!midiInputPresent)&&in.isNotEmpty()){newIn=juce::MidiInput::openDevice(in,this);if(!newIn)throw std::runtime_error("Cannot open MIDI input");}
  if((out!=outputPort||!midiOutputPresent)&&out.isNotEmpty()){newOut=juce::MidiOutput::openDevice(out);if(!newOut)throw std::runtime_error("Cannot open MIDI output");}
  if(in!=inputPort||newIn){if(externalIn)externalIn->stop();externalIn=std::move(newIn);inputPort=in;if(externalIn)externalIn->start();}
  if(out!=outputPort||newOut){if(externalOut)externalOut->stopBackgroundThread();externalOut=std::move(newOut);outputPort=out;if(externalOut)externalOut->startBackgroundThread();}
  {const juce::ScopedLock l(lock);hardware=cfg;midiInputPresent=bool(externalIn);midiOutputPresent=bool(externalOut);nextMidiPresenceCheck=0;channels[track].midiChannel=channel;incomingCC=-1;incomingTransport=0;lastAppliedCC=-1;resetClockMonitor();midiInputQueue.reset(sampleRate);}
 }
 bool updateIdle(){
  const juce::ScopedLock l(lock);if(transport||countIn.active||reviewPlaying||printing||captureActive.load()||loadingPlugin||vinylDeskOpen||recordingChooserPending)return false;
#if ORION_EMBEDDED
  if(pendingPackage||pendingApplyToken.isNotEmpty())return false;
#endif
  return true;
 }
 bool transitionIdle(){if(!updateIdle()||scanActive||updateTransfer||fullSaveInProgress||saveRequestToken.isNotEmpty()||vinylPending)return false;for(int i=0;i<juce::TopLevelWindow::getNumTopLevelWindows();++i){auto* w=juce::TopLevelWindow::getTopLevelWindow(i);if(w&&w->isVisible()&&dynamic_cast<juce::DialogWindow*>(w))return false;}return juce::Component::getNumCurrentlyModalComponents()==0;}
 void completeTransition(int intent){
  if(!transitionIdle()){setEnabled(true);setInfo("Finish active work and close studio dialogs before continuing.");return;}
  if(intent==1||intent==2){try{if(intent==2){if(!preparedUpdate)throw std::runtime_error("Verified installer unavailable");orion::verifyDownloadedInstaller(*preparedUpdate);installerAfterShutdown=preparedUpdate;}juce::JUCEApplication::getInstance()->quit();}catch(const std::exception& e){installerAfterShutdown.reset();setEnabled(true);setInfo("Update rejected: "+juce::String(e.what()));}return;}
  setEnabled(true);
#if ORION_EMBEDDED
  if(intent==3){if(composer)composer->emitEventIfBrowserIsVisible("orion-request-new-full",{});}else if(intent>=4&&intent<=8){try{if(intent==8)requestPackageOpen(false,true);else if(intent==7){auto f=selectedCheckpoint;selectedCheckpoint=juce::File();if(!f.existsAsFile()||f.getLastModificationTime()!=selectedCheckpointTime||f.getSize()!=selectedCheckpointSize)throw std::runtime_error("Checkpoint changed; select it again.");openCheckpoint(f);}else if(intent==6)showRecoveryCheckpoints();else if(intent==5){auto f=selectedProjectToOpen;selectedProjectToOpen=juce::File();if(f==juce::File())throw std::runtime_error("No selected project");requestPackageOpen(false,selectedProjectSafe,f);}else requestPackageOpen();}catch(const std::exception& e){setInfo(juce::String(e.what()));}}
#else
  if(intent==4)open.triggerClick();
#endif
 }
 void requestFullSave(int intent=0,bool forceChoose=false){
#if ORION_EMBEDDED
  if(recallBlocked()){setInfo("Incomplete project recall: reopen a project before full save.");return;}if(!composer||!loaded||!transitionIdle()){setInfo("Send the arrangement to native, stop active work and close studio dialogs before saving.");return;}transitionIntent=intent;saveAsRequested=forceChoose;saveRequestToken=juce::Uuid().toString();saveRequestAt=juce::Time::getMillisecondCounterHiRes();composer->emitEventIfBrowserIsVisible("orion-request-full-save",saveRequestToken);
#else
  juce::ignoreUnused(intent,forceChoose);setInfo("Full session saving requires the integrated composition editor; native rack export is not a full save.");
#endif
 }
 public:
 void requestTransition(int intent){
  if(transitionPrompt||!transitionIdle()){setInfo("Finish active playback, recording, archive work, saving or dialogs first.");return;}
  transitionPrompt=true;auto safe=juce::Component::SafePointer<Player>(this);auto title=intent==2?"Install update":intent==3?"New project":intent>=4?"Open project":"Close ORION";
  auto message=juce::String("Current work may contain unsaved changes. ")+sessionChangeText()+" — "+lastFullSave+". Save a full session before continuing, or explicitly discard. Idle transport is not a save.";
  auto* dialog=new juce::AlertWindow(title,message,juce::MessageBoxIconType::WarningIcon,this);
#if ORION_EMBEDDED
  dialog->addButton("Save and continue",1);dialog->addButton("Discard...",2);
#else
  dialog->setMessage(message+" Full session saving is unavailable in native-only mode.");dialog->addButton("Discard...",1);
#endif
  dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,intent](int result){if(!safe)return;safe->transitionPrompt=false;
   auto choice=orion::transitionChoice(result,ORION_EMBEDDED!=0);if(choice==orion::TransitionChoice::Save){juce::MessageManager::callAsync([safe,intent]{if(safe)safe->requestFullSave(intent);});return;}if(choice!=orion::TransitionChoice::Discard)return;
   juce::MessageManager::callAsync([safe,intent]{if(!safe)return;safe->transitionPrompt=true;juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon,"Discard unsaved work?","Unsaved changes may be lost. This cannot be undone.","Discard and continue","Cancel",safe.getComponent(),juce::ModalCallbackFunction::create([safe,intent](int accepted){if(!safe)return;safe->transitionPrompt=false;if(accepted==1)juce::MessageManager::callAsync([safe,intent]{if(safe)safe->completeTransition(intent);});}));});
  }),true);
 }
 private:
 void offerInstallUpdate(){if(preparedUpdate)requestTransition(2);}
 void downloadPublishedUpdate(std::string version,uint64_t size){
  if(!updateIdle()){setInfo("Stop the studio before starting update download.");return;}
  if(updateTransfer)return;auto transfer=std::make_shared<orion::UpdateTransfer>();transfer->total=size;updateTransfer=transfer;updateDesk.setEnabled(true);updateDesk.setButtonText("Cancel update");setInfo("Downloading ORION "+juce::String(version)+"...");
  auto safe=juce::Component::SafePointer<Player>(this);auto root=studioProfileDirectory().getChildFile("Updates");
  bool started=juce::Thread::launch([safe,root,version,transfer]{
   std::optional<orion::VerifiedInstaller> ready;juce::String error;
   try{ready=orion::downloadUpdate(version,root,*transfer);}catch(const std::exception& e){error=juce::String(e.what());}
   juce::MessageManager::callAsync([safe,transfer,ready,error]{if(!safe||safe->updateTransfer!=transfer)return;safe->updateTransfer.reset();if(ready){safe->preparedUpdate=ready;safe->updateDesk.setButtonText("Install update");safe->setInfo("Verified update ready. Save your project, then select Install update.");}else{safe->updateDesk.setButtonText("Check updates");safe->setInfo("Update not installed: "+error);juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"ORION update",error);}});
  });
  if(!started){updateTransfer.reset();updateDesk.setButtonText("Check updates");setInfo("Cannot start update download.");}
 }
 void checkUpdates(){
#if ORION_TEST_PROFILE
  setInfo("Private RC7 test build: published updates disabled. Use the separate test installer.");return;
#endif
  if(updateTransfer){updateTransfer->cancel=true;setInfo("Cancelling update download...");return;}if(preparedUpdate){offerInstallUpdate();return;}
  if(!updateIdle()){setInfo("Stop transport and finish studio operations before checking updates.");return;}
  updateDesk.setEnabled(false);setInfo("Checking published ORION Windows releases...");auto safe=juce::Component::SafePointer<Player>(this);
  bool started=juce::Thread::launch([safe]{
   juce::String message;std::string found;uint64_t size=0;
   try{
    const std::string current=ORION_RELEASE_VERSION;auto best=orion::parseReleaseVersion(current);if(!best)throw std::runtime_error("Invalid installed version");
    juce::URL url("https://api.github.com/repos/butterfish1918-stack/butterfish1918.github.io/releases?per_page=100");int status=0;
    auto stream=url.createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs(8000).withStatusCode(&status).withExtraHeaders("Accept: application/vnd.github+json\r\nUser-Agent: ORION-Studio\r\n"));
    if(!stream||status!=200)throw std::runtime_error("Release service unavailable");
    juce::MemoryBlock bytes;stream->readIntoMemoryBlock(bytes,2*1024*1024+1);if(bytes.getSize()>2*1024*1024)throw std::runtime_error("Release response exceeds limit");
    auto data=juce::JSON::parse(juce::String::fromUTF8(static_cast<const char*>(bytes.getData()),int(bytes.getSize())));auto* releases=data.getArray();if(!releases)throw std::runtime_error("Invalid release response");
    for(auto& entry:*releases){auto* o=entry.getDynamicObject();if(!o||bool(o->getProperty("draft")))continue;auto tag=o->getProperty("tag_name").toString().toStdString();const std::string prefix="orion-studio-v";if(tag.compare(0,prefix.size(),prefix)!=0)continue;auto version=tag.substr(prefix.size());auto parsed=orion::parseReleaseVersion(version);if(!parsed||!(*best<*parsed))continue;auto assets=o->getProperty("assets");auto* list=assets.getArray();if(!list)continue;uint64_t installer=0;bool checksum=false;auto expected=orion::releaseInstallerName(version);for(auto& item:*list)if(auto* asset=item.getDynamicObject()){auto name=asset->getProperty("name").toString().toStdString();auto n=juce::int64(asset->getProperty("size"));if(name==expected&&n>0&&uint64_t(n)<=orion::updateInstallerLimit)installer=uint64_t(n);if(name==expected+".sha256"&&n>0&&n<=512)checksum=true;}if(installer&&checksum){best=parsed;found=version;size=installer;}}
    if(found.empty())message="No newer published ORION Windows installer found. Installed: "+juce::String(current);
    else message="ORION "+juce::String(found)+" is available ("+juce::String(double(size)/(1024*1024),1)+" MiB). Download the installer and verify its SHA-256? Installation requires separate confirmation.";
   }catch(const std::exception& e){message="Update check failed: "+juce::String(e.what());found.clear();}
   juce::MessageManager::callAsync([safe,message,found,size]{if(!safe)return;safe->updateDesk.setEnabled(true);safe->setInfo(message);if(found.empty())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,"ORION Studio updates",message);else juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::InfoIcon,"ORION Studio updates",message,"Download update","Later",safe.getComponent(),juce::ModalCallbackFunction::create([safe,found,size](int result){if(safe&&result==1)safe->downloadPublishedUpdate(found,size);}));});
  });if(!started){updateDesk.setEnabled(true);setInfo("Cannot start update check.");}
 }
 void showDiagnostics(){
  auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component,private juce::Timer{
   juce::TextEditor report,actionResult;juce::TextButton reset{"Reset counters"},ack{"Acknowledge plugin recovery"};std::function<juce::String()> read;std::function<void()> clear;std::function<void()> recover;
   Panel(std::function<juce::String()> r,std::function<void()> c,std::function<void()> a):read(std::move(r)),clear(std::move(c)),recover(std::move(a)){addAndMakeVisible(report);addAndMakeVisible(reset);addAndMakeVisible(ack);addAndMakeVisible(actionResult);actionResult.setMultiLine(true);actionResult.setReadOnly(true);ack.onClick=[this]{try{recover();actionResult.setText("Acknowledgement completed; check recovery state above.",false);timerCallback();}catch(const std::exception& e){actionResult.setText("Recovery failed: "+juce::String(e.what()),false);}};report.setMultiLine(true);report.setReadOnly(true);reset.onClick=[this]{clear();timerCallback();};setSize(780,620);timerCallback();startTimerHz(2);}
   void timerCallback()override{report.setText(read(),false);}
   void resized()override{auto r=getLocalBounds().reduced(12);auto row=r.removeFromBottom(34);reset.setBounds(row.removeFromLeft(160));ack.setBounds(row.removeFromLeft(260).reduced(2));actionResult.setBounds(r.removeFromBottom(48));report.setBounds(r.reduced(0,4));}
  };
  auto panel=std::make_unique<Panel>([safe]()->juce::String{if(!safe)return "Session closed";auto& h=safe->health;juce::String out;
   out<<"Plugin library: "<<(safe->libraryWritable?"Writable":"READ-ONLY")<<" | Exclusive access: "<<(safe->libraryLockHeld?"yes":"no")<<"\n";if(safe->libraryError.isNotEmpty())out<<"Library error: "<<safe->libraryError<<"\n";out<<"PLUGIN RECOVERY: "<<(safe->pluginRecoveryPending?"ACTIVE — normal plugin loading disabled":"No recovery gate")<<"\n";if(safe->pluginRecoveryPending){out<<"Previous session touched these candidates (not proven crash causes):\n";for(auto& p:safe->previousPlugins.candidates)out<<juce::String(p)<<"\n";if(safe->recoveryJournalError.isNotEmpty())out<<"Journal error: "<<safe->recoveryJournalError<<"\n";out<<"Use safe open; acknowledge only when ready to retry trusted plugins. Individual quarantine remains.\n";}out<<"\n";
   out<<"ORION AUDIO HEALTH / cumulative since reset\n\nCallbacks: "<<juce::String(juce::int64(h.callbacks.load()))<<"\nLock misses (silenced blocks): "<<juce::String(juce::int64(h.lockMisses.load()))<<"\nSilenced frames from lock contention: "<<juce::String(juce::int64(h.missedFrames.load()))<<"\nCallbacks over nominal block deadline: "<<juce::String(juce::int64(h.overBudget.load()))<<"\nInvalid blocks: "<<juce::String(juce::int64(h.invalidBlocks.load()))<<"\nProcessing faults: "<<juce::String(juce::int64(h.pluginFaults.load()))<<"\nLast / worst callback: "<<juce::String(double(h.lastMicros.load())/1000,3)<<" / "<<juce::String(double(h.worstMicros.load())/1000,3)<<" ms\n";
   out<<"\nSAMPLED PROCESSING STAGES (1 in 16 transport blocks; not whole-system CPU)\n";for(size_t i=0;i<orion::audioStageCount;++i){auto& stage=safe->stageProfiler.stages[i];auto n=stage.count.load();auto total=stage.total.load();out<<orion::audioStageNames[i]<<": "<<juce::String(n?double(total)/n/1000.:0.,3)<<" mean / "<<juce::String(double(stage.peak.load())/1000.,3)<<" peak ms ("<<juce::String(juce::int64(n))<<" samples)\n";}
   auto& watch=safe->deviceWatch;auto now=orion::deviceMillis(),last=watch.last.load();out<<"\nDevice prepared: "<<(watch.prepared.load()?"yes":"no")<<" / callbacks healthy: "<<(watch.ready(now)?"yes":"no")<<"\nDevice starts/stops/stalls: "<<juce::String(juce::int64(watch.starts.load()))<<" / "<<juce::String(juce::int64(watch.stops.load()))<<" / "<<juce::String(juce::int64(watch.stalls.load()))<<"\nLast callback age: "<<juce::String(juce::int64(now>=last?now-last:0))<<" ms (watchdog "<<juce::String(juce::int64(watch.timeout.load()))<<" ms)\n";
   if(auto* dev=safe->deviceManager.getCurrentAudioDevice()){out<<"Driver / device: "<<dev->getTypeName()<<" / "<<dev->getName()<<"\nOpen: "<<(dev->isOpen()?"yes":"no")<<" / playing: "<<(dev->isPlaying()?"yes":"no")<<"\nReported input/output latency: "<<dev->getInputLatencyInSamples()<<" / "<<dev->getOutputLatencyInSamples()<<" samples\n";auto names=[&](juce::String label,const juce::StringArray& list,const juce::BigInteger& bits){out<<label<<": ";for(int i=0;i<list.size();++i)if(bits[i])out<<juce::String(i+1)<<" "<<list[i]<<"; ";out<<"\n";};names("Active inputs",dev->getInputChannelNames(),dev->getActiveInputChannels());names("Active outputs",dev->getOutputChannelNames(),dev->getActiveOutputChannels());out<<"Available sample rates: ";for(auto rate:dev->getAvailableSampleRates())out<<juce::String(rate,0)<<" ";out<<"\nAvailable buffers: ";for(auto size:dev->getAvailableBufferSizes())out<<size<<" ";out<<"\nNominal block duration: "<<juce::String(1000.*dev->getCurrentBufferSizeSamples()/std::max(1.,dev->getCurrentSampleRate()),2)<<" ms\n";}
   const juce::ScopedTryLock l(safe->lock);if(l.isLocked()){size_t streams=safe->reviewReaders.size()+size_t(std::count_if(safe->readAhead.begin(),safe->readAhead.end(),[](auto& r){return bool(r);}));if(safe->printing)streams+=size_t(std::count_if(safe->printing->reampReaders.begin(),safe->printing->reampReaders.end(),[](auto& r){return bool(r);}));int plugins=0;safe->eachSlot([&](Slot& sl,bool){plugins+=bool(sl.instance);});out<<"\nLoaded plugin instances: "<<plugins<<"\nLive stream readers: "<<juce::String(int(streams))<<" / estimated PCM cache + scratch "<<juce::String(double(streams)*(131072+8192)*2*sizeof(float)/(1024*1024),1)<<" MiB (excludes decoder overhead)\n";out<<"\nDevice: "<<juce::String(safe->sampleRate,0)<<" Hz / "<<safe->maxBlock<<" frames\nDecoded audio: "<<juce::String(double(safe->clipBytes(safe->audioClips))/(1024*1024),1)<<" / 256 MiB\nDisk-backed clips: "<<int(std::count_if(safe->audioClips.begin(),safe->audioClips.end(),[](auto& c){return !c.resident();}))<<"\nRead-ahead failures: "<<juce::String(juce::int64(safe->diskUnderruns.load()))<<"\nClips: "<<int(safe->audioClips.size())<<" / "<<int(orion::clipLimit)<<"\n";}return out;
  },[safe]{if(safe){safe->health.reset();safe->stageProfiler.reset();safe->diskUnderruns=0;}},[safe]{if(safe)safe->acknowledgePluginRecovery();});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION audio health diagnostics";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 orion::HardwareCaptureStatus hardwareCaptureReady(int source)const noexcept{auto pre=currentHardwarePreflight();auto choice=orion::resolveRecordInput(source,physicalInputs,inputChannels);return orion::hardwareCaptureStatus(choice.tap==0&&choice.channels>0,pre.outputAvailable,pre.clock||pre.liveExternal>0,hardware.transport,loaded&&!transport&&!countIn.active&&!reviewPlaying&&!writer&&!printing&&!captureActive.load()&&!loadingPlugin&&!scanActive&&!saveHold()&&!recallBlocked());}
 juce::String hardwareDeskStatus(){const juce::ScopedTryLock l(lock);if(!l.isLocked())return "Studio busy";auto pre=currentHardwarePreflight();auto bpm=orion::observedClockBpm(midiNowUs(),lastClockUs.load(),clockPeriodUs.load(),clockPulseCount.load());juce::String s="Input: "+juce::String(midiInputPresent?"connected":"off / reconnect")+" | Output: "+juce::String(midiOutputPresent?"connected":"off / reconnect")+" | Received: "+juce::String(juce::int64(midiMessageCount.load()));s<<"\nClock: "<<(bpm>0?juce::String(bpm,1)+" BPM observed":juce::String("no stable incoming clock"))<<" | Project: "<<juce::String(session.bpm,1)<<" BPM"<<"\nLive external tracks: "<<juce::String(pre.liveExternal)<<" | "<<(hardware.clock?"ORION clock master":hardware.transport?"Incoming Start/Stop only":"Local transport")<<"\nReturn: "<<recordSource.getText()<<"\n"<<orion::hardwareCaptureMessage(hardwareCaptureReady(recordSource.getSelectedId()));return s;}
 void alignHardwareReturn(int track){
  if(!mixEditable()||track<0||track>=int(session.tracks.size())){setInfo("Stop recording and select a destination track.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto projectRev=recordingProjectRevision;
  chooser=std::make_unique<juce::FileChooser>("Choose hardware return or calibration WAV",recordingFile,"*.wav");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,rev,projectRev,track](const juce::FileChooser& f){
   if(!safe||f.getResult()==juce::File())return;try{
    if(!safe->mixEditable()||safe->clipRevision!=rev||safe->recordingProjectRevision!=projectRev)throw std::runtime_error("Session changed; reopen alignment");
    auto file=f.getResult();auto reader=safe->openWave(file);double rate=reader->sampleRate;auto frames=uint64_t(reader->lengthInSamples);auto modified=file.getLastModificationTime();auto bytes=file.getSize();int n=int(std::min<uint64_t>(frames,uint64_t(rate*5.)));
    juce::AudioBuffer<float> audio(2,n);if(!reader->read(&audio,0,n,0,true,true))throw std::runtime_error("Cannot read calibration preview");if(reader->numChannels==1)audio.copyFrom(1,0,audio,0,0,n);
    struct AlignPanel final:juce::Component{
     juce::Label title,help,result,preview,thresholdLabel,expectedLabel,measuredLabel,offsetLabel,stepLabel;juce::Slider threshold,expected,measured,offset,step;juce::TextButton detect{"Detect candidate onset"},use{"Use measured delay"},add{"Import aligned reference"};juce::ToggleButton clearRoute{"Disable destination external MIDI route"};juce::AudioBuffer<float> samples;double rate;uint64_t frames;double bpm;int steps;
     std::function<void(int,double,bool)> commit;
     AlignPanel(juce::String file,juce::String dest,juce::AudioBuffer<float> wave,double sr,uint64_t count,int total,double tempo,std::function<void(int,double,bool)> fn):samples(std::move(wave)),rate(sr),frames(count),bpm(tempo),steps(total),commit(std::move(fn)){
      for(auto* v:std::array<juce::Component*,18>{&title,&help,&result,&preview,&thresholdLabel,&expectedLabel,&measuredLabel,&offsetLabel,&stepLabel,&threshold,&expected,&measured,&offset,&step,&detect,&use,&add,&clearRoute})addAndMakeVisible(*v);
      title.setText(file+" → "+dest,juce::dontSendNotification);help.setText("Use an isolated reference transient with a known expected time. Detection scans the first five seconds; verify the candidate. Offset trims source metadata, never the WAV.",juce::dontSendNotification);
      thresholdLabel.setText("Threshold (dBFS)",juce::dontSendNotification);expectedLabel.setText("Expected onset (ms)",juce::dontSendNotification);measuredLabel.setText("Recorded onset (ms)",juce::dontSendNotification);offsetLabel.setText("Source trim (ms)",juce::dontSendNotification);stepLabel.setText("Destination step (0-based)",juce::dontSendNotification);
      auto config=[](juce::Slider& s,double lo,double hi,double inc,double v){s.setRange(lo,hi,inc);s.setValue(v,juce::dontSendNotification);s.setSliderStyle(juce::Slider::LinearHorizontal);s.setTextBoxStyle(juce::Slider::TextBoxRight,false,95,25);};
      config(threshold,-60,-3,1,-30);config(expected,0,10000,.001,0);config(measured,0,10000,.001,0);config(offset,0,10000,.001,0);config(step,0,steps-1,1,0);
      detect.onClick=[this]{try{auto frame=orion::hardwareTransient(samples.getReadPointer(0),samples.getReadPointer(1),size_t(samples.getNumSamples()),std::pow(10.,threshold.getValue()/20.));if(frame<0)throw std::runtime_error("No threshold crossing in first five seconds");measured.setValue(frame*1000./rate,juce::dontSendNotification);result.setText("Candidate at sample "+juce::String(juce::int64(frame))+"; confirm reference and use measured delay.",juce::dontSendNotification);repaint();}catch(const std::exception& e){result.setText(e.what(),juce::dontSendNotification);}};
      use.onClick=[this]{try{auto delay=orion::hardwareDelayMs(measured.getValue(),expected.getValue());if(delay<0||delay>10000)throw std::runtime_error("Negative or excessive delay: choose a different placement/reference; cannot trim backwards");offset.setValue(delay,juce::sendNotificationSync);result.setText("Correction set. Verify the preview and import deliberately.",juce::dontSendNotification);}catch(const std::exception& e){result.setText(e.what(),juce::dontSendNotification);}};
      auto refresh=[this]{try{auto c=orion::alignedHardwareClip("preview.wav",0,int(step.getValue()),offset.getValue(),rate,frames,1,steps,bpm);preview.setText("Trim "+juce::String(c.offset*1000.,3)+" ms | "+juce::String(c.length,3)+" s placed | original retained",juce::dontSendNotification);add.setEnabled(true);}catch(const std::exception& e){preview.setText(e.what(),juce::dontSendNotification);add.setEnabled(false);}repaint();};
      offset.onValueChange=step.onValueChange=refresh;measured.onValueChange=[this]{repaint();};expected.onValueChange=[this]{repaint();};
      add.onClick=[this]{try{commit(int(step.getValue()),offset.getValue(),clearRoute.getToggleState());add.setEnabled(false);detect.setEnabled(false);use.setEnabled(false);offset.setEnabled(false);step.setEnabled(false);result.setText("Imported ordinary audio reference. Inspect timeline and save project.",juce::dontSendNotification);}catch(const std::exception& e){result.setText(e.what(),juce::dontSendNotification);}};
      clearRoute.setTooltip("Optional: turn off external MIDI notes on this track only; internal instruments are unchanged.");setSize(790,650);refresh();
     }
     void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff181e1c));auto area=juce::Rectangle<int>(12,110,getWidth()-24,110);g.setColour(juce::Colour(0xff293a30));g.fillRect(area);g.setColour(juce::Colour(0xff9cb6a2));int width=area.getWidth(),n=samples.getNumSamples();for(int x=0;x<width;++x){int a=int(int64_t(x)*n/width),b=std::min(n,std::max(a+1,int(int64_t(x+1)*n/width)));float peak=0;for(int i=a;i<b;++i)peak=std::max({peak,std::abs(samples.getSample(0,i)),std::abs(samples.getSample(1,i))});int v=int(std::min(1.f,peak)*(area.getHeight()/2-2));g.drawVerticalLine(area.getX()+x,float(area.getCentreY()-v),float(area.getCentreY()+v+1));}auto marker=[&](double ms,juce::Colour c){double f=ms*rate/1000.;if(f>=0&&f<n){g.setColour(c);g.drawVerticalLine(area.getX()+int(f/n*width),float(area.getY()),float(area.getBottom()));}};marker(measured.getValue(),juce::Colour(0xff83c9df));marker(offset.getValue(),juce::Colour(0xffd8b772));}
     void resized()override{auto r=getLocalBounds().reduced(12);title.setBounds(r.removeFromTop(32));help.setBounds(r.removeFromTop(60));r.removeFromTop(120);juce::Label* labels[]={&thresholdLabel,&expectedLabel,&measuredLabel,&offsetLabel,&stepLabel};juce::Slider* controls[]={&threshold,&expected,&measured,&offset,&step};for(int i=0;i<5;i++){auto row=r.removeFromTop(36);labels[i]->setBounds(row.removeFromLeft(210));controls[i]->setBounds(row);}auto row=r.removeFromTop(38);detect.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));use.setBounds(row.reduced(2));preview.setBounds(r.removeFromTop(34));clearRoute.setBounds(r.removeFromTop(30));add.setBounds(r.removeFromTop(34));result.setBounds(r);}
    };
    auto panel=std::make_unique<AlignPanel>(file.getFileName(),(size_t(track)<safe->trackNames.size()?juce::String(safe->trackNames[size_t(track)]):"Track "+juce::String(track+1)),std::move(audio),rate,frames,safe->session.bars*16,safe->session.bpm,[safe,rev,projectRev,track,file,rate,frames,modified,bytes](int step,double delay,bool disable){
     if(!safe||!safe->mixEditable()||safe->clipRevision!=rev||safe->recordingProjectRevision!=projectRev||file.getSize()!=bytes||file.getLastModificationTime()!=modified)throw std::runtime_error("Session or source changed; reopen alignment");
     auto reader=safe->openWave(file);if(reader->sampleRate!=rate||uint64_t(reader->lengthInSamples)!=frames)throw std::runtime_error("Source format changed");
     orion::AudioClip clip;clip.diskRate=rate;clip.diskFrames=frames;clip.spec=orion::alignedHardwareClip(file.getFullPathName().toStdString(),track,step,delay,rate,frames,int(safe->session.tracks.size()),safe->session.bars*16,safe->session.bpm);clip.validateSource();
     {const juce::ScopedLock l(safe->lock);if(safe->transport||safe->countIn.active||safe->reviewPlaying)throw std::runtime_error("Stop playback before importing");if(safe->audioClips.size()>=orion::clipLimit)throw std::runtime_error("Maximum 128 clips");if(safe->channels[track].committed)throw std::runtime_error("Choose a non-committed destination track");safe->resetLocked();safe->audioClips.push_back(std::move(clip));if(disable)safe->channels[track].midiChannel=0;++safe->clipRevision;}
     safe->setInfo("Aligned hardware WAV reference added. Original retained. Check internal instrument and MIDI routing before playback.");
    });
    juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION hardware return alignment";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
   }catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}
  });
 }
 void showHardware(){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Open a session and stop recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;int track=chosenTrack;
  struct Panel final:juce::Component,private juce::Timer{
   juce::ComboBox input,output,channel,target,cc,ccChannel;juce::ToggleButton clock{"Send MIDI clock / start / stop"},transport{"Accept Start/Stop only (local BPM)"};juce::TextButton apply{"Apply ports and routing"},learn{"Learn last CC"},panic{"Stop / MIDI panic"},prepare{"Prepare audio return"},capture{"Record return + play"},alignReturn{"Align / import return"};juce::Label status,heading,diagnostics;
   juce::Array<juce::MidiDeviceInfo> inputs=juce::MidiInput::getAvailableDevices(),outputs=juce::MidiOutput::getAvailableDevices();
   std::function<void(juce::String,juce::String,orion::HardwareSettings,int)> save;std::function<int()> read;std::function<void()> halt,prepareReturn,captureReturn,align;std::function<juce::String()> readStatus;
   void timerCallback()override{diagnostics.setText(readStatus(),juce::dontSendNotification);}
   Panel(juce::String in,juce::String out,orion::HardwareSettings h,int route,int track,int tracks,std::function<void(juce::String,juce::String,orion::HardwareSettings,int)> fn,std::function<int()> r,std::function<void()> p,std::function<juce::String()> report,std::function<void()> prep,std::function<void()> rec,std::function<void()> alignFn):save(std::move(fn)),read(std::move(r)),halt(std::move(p)),prepareReturn(std::move(prep)),captureReturn(std::move(rec)),align(std::move(alignFn)),readStatus(std::move(report)){
    for(auto* c:std::array<juce::Component*,17>{&input,&output,&channel,&target,&cc,&ccChannel,&clock,&transport,&apply,&learn,&panic,&status,&heading,&diagnostics,&prepare,&capture,&alignReturn})addAndMakeVisible(*c);
    heading.setText("MIDI output route for track "+juce::String(track+1)+" | local ports are not stored in projects",juce::dontSendNotification);
    input.addItem("Disabled",1);output.addItem("Disabled",1);input.setSelectedId(1);output.setSelectedId(1);
    for(int i=0;i<inputs.size();i++){input.addItem(inputs[i].name,i+2);if(inputs[i].identifier==in)input.setSelectedId(i+2);}
    for(int i=0;i<outputs.size();i++){output.addItem(outputs[i].name,i+2);if(outputs[i].identifier==out)output.setSelectedId(i+2);}
    channel.addItem("No external notes",1);ccChannel.addItem("Any MIDI channel",1);for(int i=1;i<=16;i++){channel.addItem("MIDI channel "+juce::String(i),i+1);ccChannel.addItem("MIDI channel "+juce::String(i),i+1);}
    target.addItem("No live input / fader target",1);for(int i=0;i<tracks;i++)target.addItem("Track "+juce::String(i+1)+" / layer 1",i+2);
    cc.addItem("No fader mapping",1);for(int i=0;i<128;i++)cc.addItem("CC "+juce::String(i),i+2);
    channel.setSelectedId(route+1);ccChannel.setSelectedId(h.ccChannel+1);target.setSelectedId(h.inputTrack+2);cc.setSelectedId(h.cc+2);clock.setToggleState(h.clock,juce::dontSendNotification);transport.setToggleState(h.transport,juce::dontSendNotification);
    learn.onClick=[this]{int v=read();if(v<0){status.setText("Apply input port, then move a controller.",juce::dontSendNotification);return;}cc.setSelectedId(((v>>8)&255)+2);ccChannel.setSelectedId(((v>>16)&255)+1);status.setText("CC learned; apply mapping.",juce::dontSendNotification);};
    panic.onClick=[this]{halt();status.setText("Emergency stop requested.",juce::dontSendNotification);};prepare.onClick=[this]{prepareReturn();};capture.onClick=[this]{captureReturn();};alignReturn.onClick=[this]{align();};clock.onClick=[this]{if(clock.getToggleState())transport.setToggleState(false,juce::dontSendNotification);};transport.onClick=[this]{if(transport.getToggleState())clock.setToggleState(false,juce::dontSendNotification);};apply.onClick=[this]{try{int i=input.getSelectedId()-2,o=output.getSelectedId()-2;orion::HardwareSettings h{clock.getToggleState(),transport.getToggleState(),target.getSelectedId()-2,cc.getSelectedId()-2,ccChannel.getSelectedId()-1};save(i>=0?inputs[i].identifier:juce::String{},o>=0?outputs[o].identifier:juce::String{},h,channel.getSelectedId()-1);status.setText("Applied. Incoming clock is diagnostic only; hardware audio returns need physical recording.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};diagnostics.setJustificationType(juce::Justification::topLeft);capture.setTooltip("Start a raw WAV writer before launching ORION playback; stop recording separately. Manual alignment required.");setSize(800,575);startTimerHz(4);
   }
   void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff181e1c));g.setColour(juce::Colours::lightgrey);const char* labels[]={"MIDI input port","MIDI output port","External note channel","Live input / fader target","Fader CC","CC MIDI channel"};for(int i=0;i<6;i++)g.drawText(labels[i],12,46+i*34,195,28,juce::Justification::centredLeft);}
   void resized()override{heading.setBounds(12,10,735,30);juce::Component* c[]={&input,&output,&channel,&target,&cc,&ccChannel};for(int i=0;i<6;i++)c[i]->setBounds(210,46+i*34,530,28);clock.setBounds(12,253,350,28);transport.setBounds(375,253,370,28);apply.setBounds(12,294,235,30);learn.setBounds(255,294,180,30);panic.setBounds(444,294,200,30);status.setBounds(12,337,765,42);diagnostics.setBounds(12,385,765,130);prepare.setBounds(12,530,250,30);capture.setBounds(270,530,250,30);alignReturn.setBounds(528,530,250,30);}
  };
  auto panel=std::make_unique<Panel>(inputPort,outputPort,hardware,channels[track].midiChannel,track,int(session.tracks.size()),[safe,rev,track](juce::String i,juce::String o,orion::HardwareSettings h,int ch){if(!safe||safe->clipRevision!=rev)throw std::runtime_error("Session changed; reopen Hardware MIDI.");safe->configureHardware(i,o,h,track,ch);},[safe]{return safe?safe->incomingCC.load():-1;},[safe]{if(safe)safe->panicHardware();},[safe,rev]{return safe&&safe->clipRevision==rev?safe->hardwareDeskStatus():juce::String("Session changed; reopen Hardware MIDI.");},[safe,rev]{if(safe&&safe->clipRevision==rev){safe->navigateWorkspace(orion::Workspace::Recording);safe->showInputMeters();}},[safe,rev]{if(safe&&safe->clipRevision==rev)safe->requestRecording(true,true);},[safe,rev,track]{if(safe&&safe->clipRevision==rev)safe->alignHardwareReturn(track);});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION external hardware MIDI";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 orion::Rack captureRecordingSetup(bool includePlugins=true){
  if(!mixEditable())throw std::runtime_error("Finish recording or plugin loading first");
  const juce::ScopedLock l(lock);if(transport||countIn.active||reviewPlaying)throw std::runtime_error("Stop transport first");if(includePlugins)resetLocked();
  orion::Rack r;r.session.bars=session.bars;r.session.bpm=session.bpm;r.session.tracks.resize(session.tracks.size());r.channels.resize(session.tracks.size());r.room=room;r.tape=tape;
  for(size_t i=0;i<r.channels.size();i++){auto& a=r.channels[i];auto& c=channels[i];a.id=i<trackIds.size()?trackIds[i]:"";a.name=i<trackNames.size()?trackNames[i]:"";a.bleed=c.bleed;a.placement=c.placement;a.microphones=c.microphones;a.calibration=c.calibration;
   if(!includePlugins)continue;
   for(int k=0;k<4;k++){auto& sl=c.rec[k];if(sl.deferred){auto p=*sl.deferred;p.track=int(i);p.slot=k+3;r.plugins.push_back(std::move(p));continue;}if(!sl.instance)continue;
    juce::MemoryBlock state;sl.instance->getStateInformation(state);if(state.getSize()>orion::pluginRawStateLimit)throw std::runtime_error("Recording plugin state exceeds limit");auto xml=sl.description.createXml();if(!xml)throw std::runtime_error("Missing recording plugin descriptor");
    r.plugins.push_back({int(i),k+3,xml->toString().toStdString(),state.toBase64Encoding().toStdString(),sl.automation,sl.comparison,sl.wet});
   }
  }orion::validateRecordingSnapshot(r);return r;
 }
 static juce::File recordingSetupDirectory(){return studioProfileDirectory().getChildFile("Recording setups");}
 void recallRecordingSetup(const orion::Rack& setup,const juce::File& history){
  auto current=captureRecordingSetup();orion::matchRecordingSnapshot(setup,current);
  // Preserve the current setup before loading any replacement native plugins.
  auto prior=orion::writeRecordingSnapshot(current);if(history.exists()||!history.replaceWithData(prior.data(),prior.size()))throw std::runtime_error("Cannot preserve previous recording setup");
  std::array<std::array<Slot,4>,16> staged;double rate=sampleRate;int block=maxBlock;
  for(auto& p:setup.plugins){
   auto xml=juce::parseXML(juce::String::fromUTF8(p.description.data(),int(p.description.size())));juce::PluginDescription desc;
   if(!xml||!desc.loadFromXml(*xml)||desc.pluginFormatName!="VST3"||desc.isInstrument||!juce::File::isAbsolutePath(desc.fileOrIdentifier))throw std::runtime_error("Invalid recording effect descriptor");
   juce::File file(desc.fileOrIdentifier);if(!file.hasFileExtension("vst3")||!file.exists())throw std::runtime_error("Recording effect bundle unavailable");auto key=libraryKey(file);beginLibraryLoad(key);
   try{
    identifyLibraryPlugin(key,desc);juce::String error;auto instance=formats.createPluginInstance(desc,rate,block,error);if(!instance)throw std::runtime_error("Cannot load recording effect: "+error.toStdString());
    juce::MemoryBlock data;if(!data.fromBase64Encoding(juce::String::fromUTF8(p.state.data(),int(p.state.size())))||data.getSize()>orion::pluginRawStateLimit)throw std::runtime_error("Invalid recording effect state");
    {const juce::ScopedLock l(lock);if(rate!=sampleRate||block!=maxBlock)throw std::runtime_error("Device changed");if(!configurePlugin(*instance,false))throw std::runtime_error("Unsupported recording effect layout");
     if(data.getSize())instance->setStateInformation(data.getData(),int(data.getSize()));
     if(instance->getTotalNumInputChannels()<2||instance->getTotalNumInputChannels()>4||instance->getTotalNumOutputChannels()!=2||instance->getLatencySamples()<0||instance->getLatencySamples()>orion::maxCompensation)throw std::runtime_error("Unsupported restored layout or latency");
     for(auto& lane:p.automation)if(!parameterMatches(*instance,lane))throw std::runtime_error("Recording automation parameter changed");
     for(auto& saved:p.comparison.states)if(!saved.empty()){juce::MemoryBlock decoded;if(!decoded.fromBase64Encoding(juce::String::fromUTF8(saved.data(),int(saved.size())))||!decoded.getSize()||decoded.getSize()>orion::pluginRawStateLimit)throw std::runtime_error("Invalid recording A/B state");}
    }
    auto& sl=staged[p.track][p.slot-3];sl.description=desc;sl.automation=p.automation;sl.comparison=p.comparison;sl.wet=p.wet;sl.instance=std::move(instance);sl.ready=true;finishLibraryLoad(key,orion::PluginResult::Ready,"Recording setup staged");
   }catch(const std::exception& e){finishLibraryLoad(key,orion::PluginResult::Failed,juce::String(e.what()));throw;}catch(...){finishLibraryLoad(key,orion::PluginResult::Failed,"Recording setup staging failed");throw std::runtime_error("Recording setup staging failed");}
  }
  editorWindow.reset();
  {const juce::ScopedLock l(lock);if(!mixEditable()||transport||countIn.active||reviewPlaying||rate!=sampleRate||block!=maxBlock)throw std::runtime_error("Session or device changed");
   resetLocked();for(size_t i=0;i<setup.channels.size();i++){auto& a=setup.channels[i];auto& c=channels[i];c.rec.swap(staged[i]);c.bleed=a.bleed;c.placement=a.placement;c.microphones=a.microphones;c.calibration=a.calibration;}room=setup.room;tape=setup.tape;++pluginRevision;
  }
  for(auto& chain:staged)for(auto& sl:chain)if(sl.instance&&sl.ready)sl.instance->releaseResources();
  refreshMixer();appendSessionEvent("Recalled recording setup; previous configuration saved as "+history.getFileName().toStdString());setInfo("Recording setup recalled; original takes and other equipment retained.");
 }
 void openDeskTool(orion::DeskTool tool,int track){
   if(!mixEditable())throw std::runtime_error("Finish recording or plugin loading first");{const juce::ScopedLock l(lock);if(track<0||track>=int(session.tracks.size())||transport||reviewPlaying||countIn.active)throw std::runtime_error("Stop transport and select a valid track");}
   chosenTrack=track;trackChoice.setSelectedId(track+1,juce::dontSendNotification);refreshMixer();
   using T=orion::DeskTool;switch(tool){case T::Room:showRoom();break;case T::Mic:showMicrophones();break;case T::Bleed:showBleed();break;case T::Soundcheck:showSoundcheck();break;case T::Tape:showTape();break;case T::RecordDesk:showMultitrackPrint();break;case T::Rehearse:rehearse.triggerClick();break;case T::Monitor:showControlRoom();break;case T::Layers:showLayerSettings();break;case T::Hardware:showHardware();break;case T::Patchbay:showPatchbay();break;case T::Timeline:showAudioTimeline();break;case T::Takes:showTakes();break;case T::Compare:showBatchReview();break;case T::Reamp:showBatchReamp();break;case T::Groups:showGroups();break;case T::Mix:workspace=orion::Workspace::Mixing;layoutWorkspace();break;case T::Setups:showRecordingSetups();break;case T::Library:showPluginLibrary();break;case T::Comp:showGraphicalComp();break;case T::Click:showMonitorClick();break;case T::Insert:if(selectedLayer()>=0){slotChoice.setSelectedId(6,juce::dontSendNotification);refreshMixer();}showInsertChain();break;}
 }
 void showHistoricalEquipment(){
  if(!mixEditable()){setInfo("Open a session and stop recording first.");return;}
  try{
   auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision,pr=pluginRevision;
   auto baseline=captureRecordingSetup(false);auto fingerprint=orion::equipmentFingerprint(baseline);
   struct Panel final:juce::Component{
    orion::Rack before;juce::ComboBox era,track;juce::ToggleButton roomPart{"Replace shared room"},tapePart{"Replace tape transport"},micPart{"Replace selected track microphone"};
    juce::Label notice,status;juce::TextEditor preview;juce::TextButton apply{"Apply selected / save previous setup"};bool applied=false;
    std::function<juce::String(orion::StudioEra,unsigned,int)> commit;
    Panel(orion::Rack b,orion::StudioEra initial,int selected,std::function<juce::String(orion::StudioEra,unsigned,int)> fn):before(std::move(b)),commit(std::move(fn)){
     for(auto* x:std::array<juce::Component*,9>{&era,&track,&roomPart,&tapePart,&micPart,&notice,&status,&preview,&apply})addAndMakeVisible(*x);
     for(size_t i=0;i<orion::historicalEquipment.size();i++)era.addItem(orion::historicalEquipment[i].name,int(i+1));era.setSelectedId(int(initial)+1);
     for(size_t i=0;i<before.channels.size();i++)track.addItem("Track "+juce::String(int(i+1))+" / "+juce::String(before.channels[i].name),int(i+1));track.setSelectedId(std::clamp(selected,0,int(before.channels.size())-1)+1);
     notice.setText("Independent of workflow era. Select only the equipment to replace; existing plugins are retained.",juce::dontSendNotification);
     preview.setMultiLine(true);preview.setReadOnly(true);preview.setScrollbarsShown(true);
     era.onChange=track.onChange=[this]{refresh();};roomPart.onClick=tapePart.onClick=micPart.onClick=[this]{refresh();};
     apply.onClick=[this]{try{auto message=commit(selection(),mask(),track.getSelectedId()-1);applied=true;apply.setEnabled(false);status.setText(message,juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
     setSize(940,560);refresh();
    }
    orion::StudioEra selection()const{return orion::StudioEra(era.getSelectedId()-1);}
    unsigned mask()const{return (roomPart.getToggleState()?1u:0u)|(tapePart.getToggleState()?2u:0u)|(micPart.getToggleState()?4u:0u);}
    void refresh(){try{int t=track.getSelectedId()-1;auto next=orion::equipmentProposal(before,selection(),mask(),t);
     preview.setText(juce::String(orion::equipmentPreset(selection()).notes)+"\n\nCURRENT\n"+juce::String(orion::equipmentSummary(before,t))+"\nPROPOSED\n"+juce::String(orion::equipmentSummary(next,t))+"\nUnselected settings, placement, spill routes, calibration and inserts are retained.",false);
     apply.setEnabled(mask()!=0&&!applied);if(!applied)status.setText("Preview only. Stop transport and return affected committed tracks to source before applying.",juce::dontSendNotification);
    }catch(const std::exception& e){apply.setEnabled(false);status.setText(juce::String(e.what()),juce::dontSendNotification);}}
    void resized()override{auto r=getLocalBounds().reduced(14);notice.setBounds(r.removeFromTop(34));auto row=r.removeFromTop(36);era.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));track.setBounds(row.reduced(2));row=r.removeFromTop(36);roomPart.setBounds(row.removeFromLeft(240));tapePart.setBounds(row.removeFromLeft(240));micPart.setBounds(row);status.setBounds(r.removeFromBottom(34));apply.setBounds(r.removeFromBottom(42).removeFromLeft(360).reduced(2));preview.setBounds(r.reduced(2));}
   };
   auto panel=std::make_unique<Panel>(std::move(baseline),studioProfile.era,chosenTrack,[safe,rev,pr,fingerprint](orion::StudioEra era,unsigned mask,int track){
    if(!safe||!safe->mixEditable()||safe->clipRevision!=rev||safe->pluginRevision!=pr)throw std::runtime_error("Session changed; reopen era equipment");
    if(!mask)throw std::runtime_error("Select equipment first");
    auto before=safe->captureRecordingSetup(false);if(orion::equipmentFingerprint(before)!=fingerprint)throw std::runtime_error("Equipment changed since preview; reopen era equipment");
    auto next=orion::equipmentProposal(before,era,mask,track);
    auto checkReady=[&]{if(!safe->mixEditable()||safe->transport||safe->countIn.active||safe->reviewPlaying||safe->clipRevision!=rev||safe->pluginRevision!=pr)throw std::runtime_error("Stop transport or reopen era equipment");
     if((mask&3u)&&std::any_of(safe->channels.begin(),safe->channels.begin()+before.channels.size(),[](auto& c){return c.committed;}))throw std::runtime_error("Return committed tracks to source before changing shared equipment");
     if((mask&4u)&&safe->channels[size_t(track)].committed)throw std::runtime_error("Return selected track to source before changing microphone");};
    {const juce::ScopedLock l(safe->lock);checkReady();}
    auto full=safe->captureRecordingSetup();if(orion::equipmentFingerprint(full)!=fingerprint)throw std::runtime_error("Equipment changed; reopen preview");
    auto bytes=orion::writeRecordingSnapshot(full);auto dir=recordingSetupDirectory();if(!dir.createDirectory().wasOk())throw std::runtime_error("Cannot create recording setup directory");
    auto file=dir.getChildFile("Before era equipment "+juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S")+"-"+juce::Uuid().toString().substring(0,8)+".orion-setup");
    if(file.exists()||!file.replaceWithData(bytes.data(),bytes.size()))throw std::runtime_error("Cannot save previous equipment; nothing applied");
    {const juce::ScopedLock l(safe->lock);checkReady();if(mask&1u)safe->room=next.room;if(mask&2u)safe->tape=next.tape;if(mask&4u)safe->channels[size_t(track)].microphones=next.channels[size_t(track)].microphones;safe->resetLocked();}
    safe->refreshMixer();safe->appendSessionEvent(std::string("Applied era equipment: ")+orion::equipmentPreset(era).name+" / previous setup "+file.getFileName().toStdString());safe->setInfo("Era equipment applied; previous setup saved. Audition before recording.");
    return juce::String("Saved previous setup: ")+file.getFileName();
   });
   juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION historical equipment configurations";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
  }catch(const std::exception& e){setInfo(juce::String(e.what()));}
 }
 void showRecordingPreflight(){
  auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component{
   juce::TextEditor report;juce::TextButton refresh{"Refresh preflight"};std::function<juce::String()> read;
   explicit Panel(std::function<juce::String()> fn):read(std::move(fn)){
    addAndMakeVisible(report);addAndMakeVisible(refresh);report.setMultiLine(true);report.setReadOnly(true);report.setScrollbarsShown(true);
    refresh.onClick=[this]{update();};setSize(850,620);update();
   }
   void update(){try{report.setText(read(),false);}catch(const std::exception& e){report.setText(juce::String("Preflight unavailable: ")+e.what(),false);}}
   void resized()override{auto r=getLocalBounds().reduced(12);refresh.setBounds(r.removeFromBottom(38).removeFromLeft(200).reduced(2));report.setBounds(r.reduced(2));}
  };
  auto panel=std::make_unique<Panel>([safe]()->juce::String{
   if(!safe)throw std::runtime_error("Session closed");
   auto patch=safe->patchSnapshot();
   const juce::ScopedLock l(safe->lock);
   std::vector<orion::PreflightTrack> tracks(patch.channels.size());
   for(auto& c:safe->audioClips)if(c.spec.take&&c.spec.active&&c.spec.track>=0&&size_t(c.spec.track)<tracks.size()&&!c.spec.dryPath.empty())tracks[size_t(c.spec.track)].activeDryReference=true;
   auto h=safe->currentHardwarePreflight();juce::String report;
   report<<"AUDIO AND EXTERNAL HARDWARE\n"<<(safe->audioReady()?"Approved audio device ready":"BLOCKED: audio device unavailable or unapproved")<<"\n";
   report<<"Live external MIDI tracks: "<<h.liveExternal<<" | Output: "<<(h.outputAvailable?"available":"not connected / reapply")<<"\n";
   if(h.missingOutput())report<<"BLOCKED: normal playback needs the configured MIDI output.\n";
   if(h.missingInput())report<<"WARNING: configured live MIDI input, CC or transport is unavailable.\n";
   if(h.printOmitsExternal())report<<"BLOCKED: internal performance print and mix WAV do not capture external audio returns. Record raw audio, import and commit/clear live external routes.\n";
   if(h.clock)report<<"MIDI clock is sent only during normal playback, not internal print or rehearsal.\n";
   report<<"Raw recording: "<<(safe->inputChannels?"physical inputs available":"no enabled physical inputs")<<" | destination: "<<(safe->projectRecordingDirectory==juce::File()?juce::String("choose before recording"):safe->projectRecordingDirectory.getFullPathName())<<"\n";
   if(safe->projectRecordingDirectory.isDirectory()){auto free=safe->projectRecordingDirectory.getBytesFreeOnVolume();if(free>=0)report<<"Recording volume free: "<<juce::String(double(free)/1073741824.,2)<<" GiB\n";}
   report<<"Hardware presence is not proof of signal, clock lock or external instrument response.\n\n";
   return report+juce::String(orion::recordingPreflight(patch,safe->studioProfile,tracks,safe->sampleRate,safe->maxBlock));
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION recording preflight";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showMethodAssistant(){
  if(!mixEditable()){setInfo("Open a session and finish recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto profile=studioProfile;
  struct Panel final:juce::Component{
   juce::Label header,notice,status;juce::ComboBox track;juce::TextButton preflight{"Recording preflight"};
   std::array<juce::ToggleButton,3> tasks;std::array<juce::TextEditor,3> guidance;std::array<juce::TextButton,9> shortcuts;
   std::function<void(orion::DeskTool,int)> action;
   Panel(orion::StudioProfile p,int selected,const std::vector<juce::String>& names,std::function<void(orion::DeskTool,int)> fn,std::function<void()> check):action(std::move(fn)){
    for(auto* component:std::array<juce::Component*,5>{&header,&notice,&status,&track,&preflight})addAndMakeVisible(*component);
    preflight.onClick=std::move(check);
    header.setFont(juce::FontOptions(19.f));header.setText(juce::String("Production method / ")+orion::productionTechnique(p).name,juce::dontSendNotification);
    notice.setText("Optional planning checklist. Opening a tool does not apply a preset. Checkmarks reset when closed.",juce::dontSendNotification);
    for(size_t i=0;i<names.size();i++)track.addItem(names[i],int(i+1));if(!names.empty())track.setSelectedId(std::clamp(selected,0,int(names.size())-1)+1);
    track.setTextWhenNothingSelected("Choose a track");track.setTooltip("Track to open in equipment panels");
    auto& method=orion::methodAssistant(p);
    for(int i=0;i<3;i++){auto& stage=method.stages[size_t(i)];addAndMakeVisible(tasks[i]);tasks[i].setButtonText(juce::String(i+1)+". "+stage.title);tasks[i].onClick=[this]{updateProgress();};
     auto& guide=guidance[i];addAndMakeVisible(guide);guide.setMultiLine(true);guide.setReadOnly(true);guide.setText(stage.task,false);
     for(int j=0;j<3;j++){auto tool=stage.tools[size_t(j)];auto& b=shortcuts[i*3+j];addAndMakeVisible(b);b.setButtonText(orion::deskToolName(tool));b.setTooltip("Open existing tool for selected track; review before changing settings.");b.onClick=[this,tool]{try{if(track.getSelectedId()<1)throw std::runtime_error("Choose a track");action(tool,track.getSelectedId()-1);updateProgress();}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};}}
    setSize(940,530);updateProgress();
   }
   void updateProgress(){int done=0;for(auto& t:tasks)done+=t.getToggleState();status.setText(juce::String(done)+" / 3 preparation stages marked reviewed (manual, not an audio analysis).",juce::dontSendNotification);}
   void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff181e1c));g.setColour(juce::Colour(0xffb5a06f));g.fillRect(0,0,getWidth(),4);}
   void resized()override{auto r=getLocalBounds().reduced(14);header.setBounds(r.removeFromTop(38));notice.setBounds(r.removeFromTop(30));auto top=r.removeFromTop(34);track.setBounds(top.removeFromLeft(460));preflight.setBounds(top.removeFromRight(210).reduced(2));status.setBounds(r.removeFromBottom(30));for(int i=0;i<3;i++){tasks[i].setBounds(r.removeFromTop(28));guidance[i].setBounds(r.removeFromTop(40).reduced(2));auto row=r.removeFromTop(36);for(int j=0;j<3;j++)shortcuts[i*3+j].setBounds(row.removeFromLeft(row.getWidth()/(3-j)).reduced(2));r.removeFromTop(8);}}
  };
  std::vector<juce::String> names;{const juce::ScopedLock l(lock);for(size_t i=0;i<session.tracks.size();i++)names.push_back("Track "+juce::String(int(i+1))+(i<trackNames.size()?" / "+juce::String(trackNames[i]):""));}
  auto panel=std::make_unique<Panel>(profile,chosenTrack,names,[safe,rev,profile](orion::DeskTool tool,int track){
   if(!safe||safe->clipRevision!=rev||safe->studioProfile.era!=profile.era||safe->studioProfile.technique!=profile.technique)throw std::runtime_error("Session or workflow changed; reopen production method");
   safe->openDeskTool(tool,track);
  },[safe]{if(safe)safe->showRecordingPreflight();});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION production method assistant";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showTapeSheet(){
  if(!mixEditable()){setInfo("Open a session and finish recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;
  orion::TapeSheet baseline;std::vector<std::string> names;
  {const juce::ScopedLock l(lock);baseline=tapeSheet;for(size_t i=0;i<session.tracks.size();i++)names.push_back(i<trackNames.size()&&!trackNames[i].empty()?trackNames[i]:"Session channel "+std::to_string(i+1));}
  struct Panel final:juce::Component{
   orion::TapeSheet draft;std::vector<std::string> names;juce::ComboBox capacity;std::array<juce::ComboBox,16> positions;std::array<juce::Label,16> labels;
   juce::TextEditor report;juce::Label status;juce::TextButton apply{"Save track sheet"},clear{"Clear allocation"};
   std::function<void(orion::TapeSheet)> save;
   Panel(orion::TapeSheet s,std::vector<std::string> n,std::function<void(orion::TapeSheet)> fn):draft(s),names(std::move(n)),save(std::move(fn)){
    for(auto* c:std::array<juce::Component*,5>{&capacity,&report,&status,&apply,&clear})addAndMakeVisible(*c);
    for(size_t i=0;i<orion::tapeCapacities.size();i++){int count=orion::tapeCapacities[i];capacity.addItem(count?juce::String(count)+"-track tape machine":"Planning disabled",int(i+1));if(count==draft.capacity)capacity.setSelectedId(int(i+1),juce::dontSendNotification);}
    report.setMultiLine(true);report.setReadOnly(true);report.setScrollbarsShown(true);
    for(size_t i=0;i<names.size();i++){addAndMakeVisible(labels[i]);addAndMakeVisible(positions[i]);labels[i].setText(juce::String(int(i+1))+" / "+juce::String(names[i]),juce::dontSendNotification);positions[i].onChange=[this,i]{draft.allocation[i]=positions[i].getSelectedId()-1;refresh();};}
    capacity.onChange=[this]{auto next=orion::tapeCapacities.at(size_t(capacity.getSelectedId()-1));for(int v:draft.allocation)if(v>next){status.setText("Clear or reassign higher positions before reducing capacity.",juce::dontSendNotification);for(size_t j=0;j<orion::tapeCapacities.size();j++)if(orion::tapeCapacities[j]==draft.capacity)capacity.setSelectedId(int(j+1),juce::dontSendNotification);return;}draft.capacity=next;rebuild();};
    clear.onClick=[this]{draft.allocation.fill(0);rebuild();};
    apply.onClick=[this]{try{save(draft);apply.setEnabled(false);status.setText("Saved. Reopen the sheet to make another revision.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    setSize(980,690);rebuild();
   }
   void rebuild(){for(size_t i=0;i<names.size();i++){auto& p=positions[i];p.clear(juce::dontSendNotification);p.addItem("Unassigned",1);for(int j=1;j<=draft.capacity;j++)p.addItem("Tape "+juce::String(j),j+1);p.setSelectedId(draft.allocation[i]+1,juce::dontSendNotification);}refresh();}
   void refresh(){report.setText(juce::String(orion::tapeSheetReport(draft,names)),false);}
   void resized()override{auto r=getLocalBounds().reduced(14);auto top=r.removeFromTop(36);capacity.setBounds(top.removeFromLeft(320).reduced(2));clear.setBounds(top.removeFromLeft(160).reduced(2));apply.setBounds(top.removeFromLeft(180).reduced(2));status.setBounds(r.removeFromBottom(34));auto left=r.removeFromLeft(r.getWidth()/2);for(size_t i=0;i<names.size();i++){auto row=left.removeFromTop(34);labels[i].setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));positions[i].setBounds(row.reduced(2));}report.setBounds(r.reduced(5));}
  };
  auto panel=std::make_unique<Panel>(baseline,names,[safe,rev,baseline](orion::TapeSheet next){
   if(!safe)throw std::runtime_error("Session closed");
   {const juce::ScopedLock l(safe->lock);if(!safe->mixEditable()||safe->clipRevision!=rev||!orion::sameTapeSheet(safe->tapeSheet,baseline))throw std::runtime_error("Session or track sheet changed; reopen");orion::validateTapeSheet(next,safe->session.tracks.size());safe->tapeSheet=next;}
   safe->setInfo("Tape allocation saved in project state; no audio changes.");
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION virtual tape track sheet";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showEraDesk(){
  if(!mixEditable()){setInfo("Open a session and finish recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto profile=studioProfile;
  struct TrackState {juce::String name;bool committed=false,hasDry=false;int takes=0;};
  struct Panel final:juce::Component,private juce::Timer{
   orion::EraDesk desk;std::vector<TrackState> tracks;juce::ComboBox track,capacity;juce::TextButton sheet{"Tape track sheet"},bounce{"Tape reduction"},generations{"Generations"},history{"History"};juce::Label header,guide,status,advice;std::array<juce::Label,3> stageTitle;std::array<juce::TextButton,9> tools;juce::TextEditor overview;
   std::function<std::vector<TrackState>()> read;std::function<void(orion::DeskTool,int)> action;
   Panel(orion::StudioProfile p,int selected,std::function<std::vector<TrackState>()> r,std::function<void(orion::DeskTool,int)> fn,std::function<void()> openSheet,std::function<void()> openBounce,std::function<void()> openGenerations,std::function<void()> openHistory):desk(orion::eraDesk(p)),read(std::move(r)),action(std::move(fn)){
    addAndMakeVisible(sheet);sheet.onClick=std::move(openSheet);addAndMakeVisible(bounce);bounce.onClick=std::move(openBounce);addAndMakeVisible(generations);generations.onClick=std::move(openGenerations);addAndMakeVisible(history);history.onClick=std::move(openHistory);
    tracks=read();for(auto* c:std::array<juce::Component*,7>{&track,&capacity,&header,&guide,&status,&overview,&advice})addAndMakeVisible(*c);
    header.setFont(juce::FontOptions(18.f));header.setText(juce::String(desk.name)+" | "+orion::productionTechnique(p).name,juce::dontSendNotification);
    advice.setText(orion::studioEra(p).advice,juce::dontSendNotification);
    for(size_t i=0;i<tracks.size();i++)track.addItem(tracks[i].name,int(i+1));track.setSelectedId(selected+1);
    for(size_t i=0;i<desk.capacity.size();i++){int n=desk.capacity[i];capacity.addItem(n?juce::String(n)+"-track planning guide":"Unrestricted planning",int(i+1));}capacity.setSelectedId(1);capacity.onChange=[this]{update();};
    overview.setMultiLine(true);overview.setReadOnly(true);overview.setScrollbarsShown(true);
    for(int i=0;i<3;i++){addAndMakeVisible(stageTitle[i]);stageTitle[i].setFont(juce::FontOptions(15.f));stageTitle[i].setColour(juce::Label::textColourId,juce::Colour(desk.accent));stageTitle[i].setText(juce::String(i+1)+"  "+desk.stages[i],juce::dontSendNotification);
     for(int j=0;j<3;j++){auto& button=tools[i*3+j];auto tool=desk.tools[i*3+j];addAndMakeVisible(button);button.setButtonText(orion::deskToolName(tool));button.setColour(juce::TextButton::buttonColourId,juce::Colour(desk.accent).darker(.65f));button.onClick=[this,tool]{try{if(track.getSelectedId()<1)throw std::runtime_error("Choose a track");action(tool,track.getSelectedId()-1);status.setText("Opened "+juce::String(orion::deskToolName(tool))+".",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};}}
    setSize(1000,590);update();
   }
   void timerCallback()override{try{tracks=read();update();}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);for(auto& b:tools)b.setEnabled(false);stopTimer();}}
   void update(){int index=capacity.getSelectedId()-1;int limit=index>=0&&index<3?desk.capacity[index]:0;int committed=0;juce::String text;
    for(auto& t:tracks){committed+=t.committed;text<<t.name<<"  |  "<<(t.committed?"COMMITTED":"SOURCE")<<"  |  "<<t.takes<<" take(s)"<<(t.hasDry?"  |  dry archive":"")<<"\n";}
    guide.setText(juce::String(int(tracks.size()))+" channels / "+juce::String(committed)+" committed"+(limit?(int(tracks.size())>limit?" | Above advisory guide":" | Within advisory guide"):" | No capacity guide")+". No audio restrictions applied.",juce::dontSendNotification);if(overview.getText()!=text)overview.setText(text,false);
   }
   void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff181e1c));g.setColour(juce::Colour(desk.accent));g.fillRect(0,0,getWidth(),4);}
   void resized()override{auto r=getLocalBounds().reduced(14);header.setBounds(r.removeFromTop(38));advice.setBounds(r.removeFromTop(30));auto row=r.removeFromTop(36);track.setBounds(row.removeFromLeft(row.getWidth()/3).reduced(2));history.setBounds(row.removeFromRight(90).reduced(2));generations.setBounds(row.removeFromRight(115).reduced(2));bounce.setBounds(row.removeFromRight(140).reduced(2));sheet.setBounds(row.removeFromRight(160).reduced(2));capacity.setBounds(row.reduced(2));guide.setBounds(r.removeFromTop(32));status.setBounds(r.removeFromBottom(32));for(int i=0;i<3;i++){stageTitle[i].setBounds(r.removeFromTop(26));auto a=r.removeFromTop(38);for(int j=0;j<3;j++)tools[i*3+j].setBounds(a.removeFromLeft(a.getWidth()/(3-j)).reduced(2));}overview.setBounds(r.reduced(2));}
  };
  auto valid=[safe,rev,profile]{if(!safe||safe->clipRevision!=rev||safe->studioProfile.era!=profile.era||safe->studioProfile.technique!=profile.technique)throw std::runtime_error("Session, takes or profile changed; reopen era desk");};
  auto panel=std::make_unique<Panel>(profile,chosenTrack,[safe,valid](){
   valid();const juce::ScopedLock l(safe->lock);std::vector<TrackState> result;for(size_t i=0;i<safe->session.tracks.size();i++){TrackState t;t.name="Track "+juce::String(int(i+1))+(i<safe->trackNames.size()?" / "+juce::String(safe->trackNames[i]):"");t.committed=safe->channels[i].committed;for(auto& c:safe->audioClips)if(c.spec.take&&c.spec.track==int(i)){++t.takes;t.hasDry|=!c.spec.dryPath.empty();}result.push_back(std::move(t));}return result;
  },[safe,valid](orion::DeskTool tool,int track){
   valid();safe->openDeskTool(tool,track);
  },[safe,valid]{try{valid();safe->showTapeSheet();}catch(const std::exception& e){if(safe)safe->setInfo(juce::String(e.what()));}},[safe,valid]{try{valid();safe->showTapeBounce();}catch(const std::exception& e){if(safe)safe->setInfo(juce::String(e.what()));}},[safe,valid]{try{valid();safe->showGenerationLibrary();}catch(const std::exception& e){if(safe)safe->setInfo(juce::String(e.what()));}},[safe,valid]{try{valid();safe->showGenerationHistory();}catch(const std::exception& e){if(safe)safe->setInfo(juce::String(e.what()));}});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle=juce::String(orion::eraDesk(profile).name);o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showStudioProfile(){
  if(!mixEditable()){setInfo("Open a session and finish recording first.");return;}auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;
  struct Panel final:juce::Component{
   juce::ComboBox era,technique;juce::Label eraLabel,techniqueLabel,eraAdvice,methodAdvice,notice,status;juce::TextButton apply{"Apply workflow profile"};
   std::function<void(orion::StudioProfile)> commit;
   Panel(orion::StudioProfile p,std::function<void(orion::StudioProfile)> fn):commit(std::move(fn)){
    for(auto* c:std::array<juce::Component*,9>{&era,&technique,&eraLabel,&techniqueLabel,&eraAdvice,&methodAdvice,&notice,&status,&apply})addAndMakeVisible(*c);
    for(size_t i=0;i<orion::studioEras.size();i++)era.addItem(orion::studioEras[i].name,int(i+1));
    for(size_t i=0;i<orion::productionTechniques.size();i++)technique.addItem(orion::productionTechniques[i].name,int(i+1));
    era.setSelectedId(int(p.era)+1);technique.setSelectedId(int(p.technique)+1);
    eraLabel.setText("Studio era",juce::dontSendNotification);techniqueLabel.setText("Production technique",juce::dontSendNotification);
    notice.setText("Interface and guidance only. No plugins, routing, room settings, audio, or mixer values are changed.",juce::dontSendNotification);
    era.onChange=technique.onChange=[this]{describe();};apply.onClick=[this]{try{commit(selection());status.setText("Profile applied. Save the project to retain your selection.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};setSize(920,320);describe();
   }
   orion::StudioProfile selection()const{return {orion::StudioEra(era.getSelectedId()-1),orion::ProductionTechnique(technique.getSelectedId()-1)};}
   void describe(){auto p=selection();eraAdvice.setText(orion::studioEra(p).advice,juce::dontSendNotification);methodAdvice.setText(orion::productionTechnique(p).advice,juce::dontSendNotification);}
   void resized()override{auto r=getLocalBounds().reduced(12);auto row=r.removeFromTop(38);eraLabel.setBounds(row.removeFromLeft(160));era.setBounds(row);eraAdvice.setBounds(r.removeFromTop(42));row=r.removeFromTop(38);techniqueLabel.setBounds(row.removeFromLeft(160));technique.setBounds(row);methodAdvice.setBounds(r.removeFromTop(50));notice.setBounds(r.removeFromTop(40));apply.setBounds(r.removeFromTop(40).removeFromLeft(270));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>(studioProfile,[safe,rev](orion::StudioProfile p){
   if(!safe||safe->clipRevision!=rev||!safe->mixEditable())throw std::runtime_error("Session changed; reopen workflow settings");orion::validateStudioProfile(p);
   {const juce::ScopedLock l(safe->lock);if(safe->transport||safe->countIn.active||safe->reviewPlaying)throw std::runtime_error("Stop transport before changing workflow");safe->studioProfile=p;safe->workspace=orion::studioEra(p).home;}
   safe->compositionExpanded=false;safe->expandComposer.setToggleState(false,juce::dontSendNotification);safe->layoutWorkspace();safe->appendSessionEvent(std::string("Workflow profile: ")+orion::studioEra(p).name+" / "+orion::productionTechnique(p).name);
   safe->setInfo("Studio workflow changed; audio and equipment unchanged.");
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION studio workflow profiles";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showRecordingSetups(){
  if(!mixEditable()){setInfo("Open a session and stop recording first.");return;}auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision,pr=pluginRevision;
  struct Panel final:juce::Component{
   juce::Label intro,detail,status;juce::TextButton save{"Save recording setup"},recall{"Recall trusted setup / history"};std::function<void(bool)> action;
   Panel(std::function<void(bool)> fn):action(std::move(fn)){for(auto* c:std::array<juce::Component*,5>{&intro,&detail,&status,&save,&recall})addAndMakeVisible(*c);
    intro.setText("Save room, microphone, spill, preamp, tape and all recording inserts.",juce::dontSendNotification);detail.setText("Recall matches the current channel order and timing. Previous setup is saved automatically.",juce::dontSendNotification);status.setText("Audio takes, instrument racks, mixing and mastering settings are not replaced.",juce::dontSendNotification);save.onClick=[this]{action(false);};recall.onClick=[this]{action(true);};setSize(880,180);}
   void resized()override{auto r=getLocalBounds().reduced(12);intro.setBounds(r.removeFromTop(32));detail.setBounds(r.removeFromTop(32));auto row=r.removeFromTop(42);save.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));recall.setBounds(row.reduced(2));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>([safe,rev,pr](bool recall){if(!safe)return;try{
   if(!safe->mixEditable()||safe->clipRevision!=rev||safe->pluginRevision!=pr)throw std::runtime_error("Session changed; reopen recording setups");
   auto dir=recordingSetupDirectory();if(!dir.createDirectory().wasOk())throw std::runtime_error("Cannot create recording setup directory");
   if(!recall){auto bytes=std::make_shared<std::string>(orion::writeRecordingSnapshot(safe->captureRecordingSetup()));safe->chooser=std::make_unique<juce::FileChooser>("Save named recording setup",dir.getChildFile("Recording setup.orion-setup"),"*.orion-setup");
    safe->chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,bytes](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;auto file=f.getResult().withFileExtension("orion-setup");if(file.exists()||!file.replaceWithData(bytes->data(),bytes->size()))safe->setInfo("Setup not saved: choose a new filename.");else safe->setInfo("Recording setup saved: "+file.getFileName());});
   }else{safe->chooser=std::make_unique<juce::FileChooser>("Recall trusted recording setup; replaces recording inserts",dir,"*.orion-setup");
    safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,rev,pr,dir](const juce::FileChooser& f){if(!safe||!f.getResult().existsAsFile())return;try{
     if(!safe->mixEditable()||safe->clipRevision!=rev||safe->pluginRevision!=pr)throw std::runtime_error("Session changed; reopen recording setups");auto file=f.getResult();if(file.getSize()<1||uint64_t(file.getSize())>orion::rackMaxBytes)throw std::runtime_error("Invalid setup file size");juce::MemoryBlock bytes;if(!file.loadFileAsData(bytes))throw std::runtime_error("Cannot read setup");
     auto setup=orion::readRecordingSnapshot(std::string(static_cast<const char*>(bytes.getData()),bytes.getSize()));auto history=dir.getChildFile("Before recall "+juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S")+"-"+juce::Uuid().toString().substring(0,8)+".orion-setup");safe->recallRecordingSetup(setup,history);
    }catch(const std::exception& e){safe->setInfo("Setup recall failed: "+juce::String(e.what()));}});
   }
  }catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION recording configuration snapshots";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showChainPresets(){
  if(!mixEditable()){setInfo("Open a session and finish recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);int track=chosenTrack;auto revision=clipRevision;auto pluginRev=pluginRevision;
  struct Panel final:juce::Component{
   juce::ComboBox scope;juce::Label info,status;juce::TextButton save{"Save chain preset"},apply{"Apply trusted preset"};
   std::function<void(bool,int)> run;
   Panel(juce::String track,std::function<void(bool,int)> fn):run(std::move(fn)){
    for(auto* c:std::array<juce::Component*,5>{&scope,&info,&status,&save,&apply})addAndMakeVisible(*c);
    for(int i=0;i<4;i++)scope.addItem(orion::presetScopeName(orion::PresetScope(i)),i+1);scope.setSelectedId(2);
    info.setText("Destination: "+track+" | Mastering applies globally",juce::dontSendNotification);status.setText("Trusted VST3 only. Apply replaces the selected scope, not the recorded audio.",juce::dontSendNotification);
    save.onClick=[this]{run(false,scope.getSelectedId()-1);};apply.onClick=[this]{run(true,scope.getSelectedId()-1);};setSize(760,200);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);info.setBounds(r.removeFromTop(34));scope.setBounds(r.removeFromTop(38));auto b=r.removeFromTop(42);save.setBounds(b.removeFromLeft(360).reduced(2));apply.setBounds(b.reduced(2));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>("Track "+juce::String(track+1),[safe,track,revision,pluginRev](bool apply,int scope){
   if(!safe||!safe->mixEditable()||safe->clipRevision!=revision||safe->pluginRevision!=pluginRev){if(safe)safe->setInfo("Session changed; reopen Chain presets.");return;}
   try{
    auto dir=studioProfileDirectory().getChildFile("Chain presets");if(!dir.createDirectory().wasOk())throw std::runtime_error("Cannot create preset directory");
    if(!apply){
     auto state=orion::captureChainPreset(safe->captureRack(),orion::PresetScope(scope),size_t(track));auto bytes=std::make_shared<std::string>(orion::writeChainPreset(state));
     safe->chooser=std::make_unique<juce::FileChooser>("Save reusable chain preset",dir.getChildFile(juce::String(orion::presetScopeName(state.scope))+".orion-chain"),"*.orion-chain");
     safe->chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,bytes](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;auto file=f.getResult().withFileExtension("orion-chain");if(file.exists()||!file.replaceWithData(bytes->data(),bytes->size()))safe->setInfo("Preset not saved: choose a new filename.");else safe->setInfo("Chain preset saved: "+file.getFileName());});
    }else{
     safe->chooser=std::make_unique<juce::FileChooser>("Choose trusted preset (replaces selected chain, reloads rack plugins)",dir,"*.orion-chain");
     safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,track,revision,pluginRev,scope](const juce::FileChooser& f){
      if(!safe||!f.getResult().existsAsFile())return;try{
       if(!safe->mixEditable()||safe->clipRevision!=revision||safe->pluginRevision!=pluginRev)throw std::runtime_error("Session changed; reopen presets");
       auto file=f.getResult();if(file.getSize()<1||uint64_t(file.getSize())>orion::rackMaxBytes)throw std::runtime_error("Invalid preset size");
       juce::MemoryBlock bytes;if(!file.loadFileAsData(bytes))throw std::runtime_error("Cannot read preset");
       auto preset=orion::readChainPreset(std::string(static_cast<const char*>(bytes.getData()),bytes.getSize()));
       if(int(preset.scope)!=scope)throw std::runtime_error("Preset scope does not match selected category");
       auto current=safe->captureRack();auto next=orion::applyChainPreset(preset,current,size_t(track));
       safe->restoreRackData(std::move(next),false,true);safe->chosenTrack=track;safe->updateTracks();safe->appendSessionEvent("Applied "+std::string(orion::presetScopeName(preset.scope))+" preset "+file.getFileName().toStdString());
       safe->setInfo("Chain preset applied. Audio files and take selection retained; save project.");
      }catch(const std::exception& e){safe->setInfo("Preset not applied: "+juce::String(e.what()));}
     });
    }
   }catch(const std::exception& e){safe->setInfo("Preset action failed: "+juce::String(e.what()));}
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION reusable chain presets";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showSessionLog(){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Open a session and finish recording or plugin loading first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;
  struct Panel final:juce::Component{
   juce::TextEditor title,artist,engineer,notes,entry,history;juce::ComboBox stage;std::array<juce::ToggleButton,8> checks;juce::Label status,summary;juce::TextButton save{"Save log"},append{"Add timestamped entry"},exportTemplate{"Save template"},importTemplate{"Apply trusted template"},exportSheet{"Export recording sheet"};
   orion::SessionLog log;std::function<void(orion::SessionLog)> commit;std::function<void(int)> file;
   Panel(orion::SessionLog l,int live,int recorded,int takes,std::function<void(orion::SessionLog)> c,std::function<void(int)> f):log(std::move(l)),commit(std::move(c)),file(std::move(f)){
    for(auto* x:std::array<juce::Component*,14>{&title,&artist,&engineer,&notes,&entry,&history,&stage,&status,&summary,&save,&append,&exportTemplate,&importTemplate,&exportSheet})addAndMakeVisible(*x);
    title.setText(juce::String(log.title));title.setTextToShowWhenEmpty("Session title",juce::Colours::grey);artist.setText(juce::String(log.artist));artist.setTextToShowWhenEmpty("Artist / ensemble",juce::Colours::grey);engineer.setText(juce::String(log.engineer));engineer.setTextToShowWhenEmpty("Engineer / producer",juce::Colours::grey);
    notes.setMultiLine(true);notes.setText(juce::String(log.notes));notes.setTextToShowWhenEmpty("Production notes and outstanding issues",juce::Colours::grey);history.setMultiLine(true);history.setReadOnly(true);entry.setTextToShowWhenEmpty("New logbook entry",juce::Colours::grey);
    for(int i=0;i<int(orion::productionStages.size());i++)stage.addItem(orion::productionStages[i],i+1);stage.setSelectedId(log.stage+1,juce::dontSendNotification);
    for(int i=0;i<8;i++){addAndMakeVisible(checks[i]);checks[i].setButtonText(orion::sessionChecks[i]);checks[i].setToggleState((log.checks&(1u<<i))!=0,juce::dontSendNotification);}
    summary.setText(juce::String(live)+" live source channels | "+juce::String(recorded)+" committed channels | "+juce::String(takes)+" retained takes",juce::dontSendNotification);
    save.onClick=[this]{store(false);};append.onClick=[this]{store(true);};exportTemplate.onClick=[this]{if(store(false))file(0);};importTemplate.onClick=[this]{if(store(false))file(1);};exportSheet.onClick=[this]{if(store(false))file(2);};refresh();setSize(900,600);
   }
   void refresh(){juce::String text;for(auto& e:log.entries)text<<juce::String(e.date)<<" | "<<juce::String(e.text)<<"\n";history.setText(text);}
   bool store(bool add){try{auto next=log;next.title=title.getText().toStdString();next.artist=artist.getText().toStdString();next.engineer=engineer.getText().toStdString();next.notes=notes.getText().toStdString();next.stage=stage.getSelectedId()-1;next.checks=0;for(int i=0;i<8;i++)if(checks[i].getToggleState())next.checks|=1u<<i;if(add)next.entries.push_back({juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString(),entry.getText().toStdString()});orion::validateLog(next);commit(next);log=std::move(next);if(add)entry.clear();refresh();status.setText("Saved to session; save the project or rack to persist.",juce::dontSendNotification);return true;}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);return false;}}
   void resized()override{title.setBounds(12,12,430,30);stage.setBounds(455,12,430,30);artist.setBounds(12,48,430,30);engineer.setBounds(455,48,430,30);summary.setBounds(12,83,870,26);for(int i=0;i<8;i++)checks[i].setBounds(12+(i%2)*445,115+(i/2)*28,440,27);notes.setBounds(12,232,430,170);history.setBounds(455,232,430,170);entry.setBounds(12,413,645,30);append.setBounds(667,413,218,30);save.setBounds(12,455,145,30);exportTemplate.setBounds(165,455,195,30);importTemplate.setBounds(368,455,230,30);exportSheet.setBounds(606,455,279,30);status.setBounds(12,495,870,60);}
  };
  int recorded=0,takes=0;for(size_t i=0;i<session.tracks.size();i++)if(channels[i].committed)++recorded;for(auto& c:audioClips)if(c.spec.take)++takes;
  auto panel=std::make_unique<Panel>(sessionLog,int(session.tracks.size())-recorded,recorded,takes,[safe,rev](orion::SessionLog l){if(!safe||safe->clipRevision!=rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen session log.");orion::validateLog(l);safe->sessionLog=std::move(l);},[safe,rev](int action){if(safe&&safe->clipRevision==rev)safe->sessionFile(action);});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION studio / session logbook";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void renderCompRecipe(size_t base,const std::vector<orion::CompPassage>& recipe,const juce::File& parent,bool dry=false){
  if(!mixEditable()||saveHold()||!parent.isDirectory())throw std::runtime_error("Stop recording, plugin work or saving and choose an existing folder");
  auto specs=clipSpecs();auto members=orion::takeMembers(specs,base);auto rate=audioClips.at(base).diskRate;auto frames=audioClips.at(base).diskFrames;
  orion::validateCompRecipe(recipe,specs,base,session.bars*16,session.bpm,rate,frames);if(dry)orion::validateDryComp(specs,base,recipe);
  if(members.size()>orion::clipLimit-audioClips.size())throw std::runtime_error("Not enough clip capacity");
  auto routes=instrumentRoutes();for(auto& m:members)for(int j=0;j<int(session.tracks.size());j++)if(!members.count(j)&&(routes[m.first][j]||routes[j][m.first]))throw std::runtime_error("Base take does not cover all linked recording channels");
  std::vector<orion::TakeMembers> donors;std::vector<orion::PunchFrames> windows;
  for(auto& p:recipe){donors.push_back(orion::takeMembers(specs,p.donor));windows.push_back(orion::punchFrames(p.range,session.bars*16,session.bpm,rate,frames));}
  auto check=[&](size_t i){if(!orion::fullCompTake(audioClips.at(i),rate,frames))throw std::runtime_error("Use untrimmed full-length takes with identical sample rates and lengths");};
  for(auto& m:members){check(m.second);for(auto& donor:donors)check(donor.at(m.first));}
  auto free=parent.getBytesFreeOnVolume();if(free>=0&&uint64_t(free)<members.size()*(dry?2:1)*(frames*6+4096))throw std::runtime_error("Insufficient disk space");
  {const juce::ScopedLock l(lock);resetLocked();}
  auto folder=parent.getChildFile("ORION Comp "+juce::Uuid().toString().substring(0,12));if(folder.exists()||!folder.createDirectory().wasOk())throw std::runtime_error("Cannot create comp folder");
  auto pending=folder.getChildFile("INCOMPLETE COMP.txt");if(!pending.replaceWithText("Comp export is incomplete or has not been added to the session. Original take files are unchanged.\n"))throw std::runtime_error("Cannot write comp status marker");
  std::vector<orion::AudioClip> staged;staged.reserve(members.size());auto batch=members.size()>1?juce::Uuid().toString().toStdString():std::string{};
  std::string notes="Base "+std::to_string(base+1)+"; ";for(auto& p:recipe)notes+="take "+std::to_string(p.donor+1)+" steps "+std::to_string(p.range.firstStep)+"-"+std::to_string(p.range.lastStep)+" fade "+std::to_string(p.range.fade)+"s; ";
  auto recipeBytes=orion::writeCompDocument({base,recipe,dry},specs,session.bars*16,session.bpm);auto recipeFile=folder.getChildFile("Source recipe.orion-comp");if(!recipeFile.replaceWithData(recipeBytes.data(),recipeBytes.size()))throw std::runtime_error("Cannot save source recipe");
  for(auto& m:members){
   auto renderVersion=[&](bool raw){
   auto reader=[&](size_t i){auto r=openWave(juce::File(juce::String(orion::compSourcePath(specs[i],raw))));if(r->sampleRate!=rate||uint64_t(r->lengthInSamples)!=frames||r->numChannels!=2)throw std::runtime_error("Comp source WAV format changed");return r;};
   auto ar=reader(m.second);std::vector<std::unique_ptr<juce::AudioFormatReader>> dr;for(auto& donor:donors)dr.push_back(reader(donor.at(m.first)));
   auto file=folder.getChildFile("Track "+juce::String(m.first+1)+(raw?" - DRY.wav":".wav"));juce::TemporaryFile temp(file);std::unique_ptr<juce::OutputStream> stream=temp.getFile().createOutputStream();if(!stream)throw std::runtime_error("Cannot create comp WAV");
   juce::WavAudioFormat format;auto writer=format.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));if(!writer)throw std::runtime_error("Cannot create comp writer");
   juce::AudioBuffer<float> a(2,8192),b(2,8192);
   for(uint64_t pos=0;pos<frames;){int n=int(std::min<uint64_t>(8192,frames-pos));if(!ar->read(&a,0,n,juce::int64(pos),true,true))throw std::runtime_error("Base WAV read failed");
    for(size_t j=0;j<windows.size();j++){auto w=windows[j];if(pos>=w.last||pos+uint64_t(n)<=w.first)continue;if(!dr[j]->read(&b,0,n,juce::int64(pos),true,true))throw std::runtime_error("Donor WAV read failed");orion::blendPunchBlock(a.getWritePointer(0),a.getWritePointer(1),b.getReadPointer(0),b.getReadPointer(1),n,pos,w);}
    if(!writer->writeFromAudioSampleBuffer(a,0,n))throw std::runtime_error("Comp WAV write failed");pos+=uint64_t(n);}
   writer.reset();auto verified=std::unique_ptr<juce::AudioFormatReader>(format.createReaderFor(temp.getFile().createInputStream().release(),true));if(!verified||verified->sampleRate!=rate||uint64_t(verified->lengthInSamples)!=frames||verified->numChannels!=2||verified->bitsPerSample!=24)throw std::runtime_error("Comp output verification failed");verified.reset();if(file.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize comp WAV");
   return file;};
   auto file=renderVersion(false);juce::File dryFile;if(dry)dryFile=renderVersion(true);
   auto clip=audioClips[m.second];clip.audio.reset();clip.spec.path=file.getFullPathName().toStdString();clip.spec.active=false;clip.spec.batch=batch;clip.spec.dryPath=dry?dryFile.getFullPathName().toStdString():std::string{};clip.spec.rating=0;clip.spec.date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();clip.spec.provenance=std::string(dry?"Parallel dry/wet comp: ":"Graphical comp: ")+std::to_string(recipe.size())+" passages";clip.spec.comment=notes.substr(0,1024);clip.validateSource();orion::validateClip(clip.spec,int(session.tracks.size()),session.bars*16,session.bpm);staged.push_back(std::move(clip));
  }
  auto next=audioClips;for(auto& clip:staged)next.push_back(std::move(clip));
  {const juce::ScopedLock l(lock);audioClips.swap(next);++clipRevision;}bool markerRemoved=pending.deleteFile();appendSessionEvent("Archived graphical comp: "+std::to_string(members.size())+" channels, "+std::to_string(recipe.size())+" passages.");setInfo(markerRemoved?"Comp archived for review; activate in Takes / comp. Original takes unchanged.":"Comp archived for review; status marker could not be removed. Original takes unchanged.");
 }
 void startTakeReview(size_t index,int first,int last,bool dry=false){
  if(!mixEditable()||!audioReady()||index>=audioClips.size())throw std::runtime_error("Take or audio device unavailable, or recording active");
  auto& c=audioClips[index];if(!orion::fullCompTake(c,sampleRate,uint64_t(std::floor(session.bars*16*15./session.bpm*sampleRate))))throw std::runtime_error("Review requires full-length takes at the device sample rate");
  auto window=orion::punchFrames({first,last,0},session.bars*16,session.bpm,sampleRate,c.diskFrames);
  auto r=openWave(juce::File(juce::String(orion::compSourcePath(c.spec,dry))));if(r->sampleRate!=sampleRate||uint64_t(r->lengthInSamples)!=c.diskFrames||r->numChannels!=2)throw std::runtime_error("Review WAV changed or dry archive mismatched");
  const juce::ScopedLock l(lock);resetLocked();auto spec=c.spec;spec.offset=double(window.first)/sampleRate;spec.length=double(window.last-window.first)/sampleRate;
  // Round the cache origin down, avoiding a floating-point offset rounding past the first frame.
  spec.offset=std::nextafter(spec.offset,0.);reviewReaders.push_back(std::make_unique<WaveReadAhead>(readThread,std::move(r),spec));reviewGain=1.f;
  reviewFirst=reviewFrame=window.first;reviewEnd=window.last;reviewPlaying=true;setInfo(dry?"Direct dry WAV review; no project take changes.":"Direct wet WAV review; no project take changes.");
 }
 struct ReviewPlan {orion::TakeMembers members;std::vector<std::string> paths;orion::PunchFrames window;double rate=48000;uint64_t frames=0;};
 ReviewPlan planBatchReview(size_t index,int first,int last,bool dry,bool linked=true){
  if(!mixEditable())throw std::runtime_error("Finish recording or plugin loading first");
  ReviewPlan p;p.members=linked?orion::takeMembers(clipSpecs(),index):orion::TakeMembers{{audioClips.at(index).spec.track,index}};p.rate=sampleRate;p.frames=uint64_t(std::floor(session.bars*16*15./session.bpm*p.rate));
  p.window=orion::punchFrames({first,last,0},session.bars*16,session.bpm,p.rate,p.frames);
  for(auto& m:p.members){auto& c=audioClips.at(m.second);if(!orion::fullCompTake(c,p.rate,p.frames))throw std::runtime_error("Review requires full-length takes at current device rate");p.paths.push_back(orion::compSourcePath(c.spec,dry));}
  return p;
 }
 std::unique_ptr<juce::AudioFormatReader> openReviewSource(const ReviewPlan& p,const std::string& path){
  auto r=openWave(juce::File(juce::String(path)));if(r->sampleRate!=p.rate||uint64_t(r->lengthInSamples)!=p.frames||r->numChannels!=2)throw std::runtime_error("Review source format mismatch");return r;
 }
 orion::RecordLevel measureReview(const ReviewPlan& p){
  std::vector<std::unique_ptr<juce::AudioFormatReader>> readers;for(auto& path:p.paths)readers.push_back(openReviewSource(p,path));
  juce::AudioBuffer<float> sum(2,8192),scratch(2,8192);orion::RecordLevel level;
  for(uint64_t pos=p.window.first;pos<p.window.last;){int n=int(std::min<uint64_t>(8192,p.window.last-pos));sum.clear();
   for(auto& r:readers){if(!r->read(&scratch,0,n,juce::int64(pos),true,true))throw std::runtime_error("Cannot measure WAV passage");for(int ch=0;ch<2;ch++){auto* src=scratch.getReadPointer(ch);for(int i=0;i<n;i++)if(!std::isfinite(src[i])||std::abs(src[i])>1)throw std::runtime_error("Invalid review source sample");sum.addFrom(ch,0,scratch,ch,0,n,1.f/float(readers.size()));}}
   level.add(sum.getReadPointer(0),sum.getReadPointer(1),n,.999);pos+=uint64_t(n);
  }return level;
 }
 void startBatchReview(const ReviewPlan& p,float gain){
  if(!std::isfinite(gain)||gain<0||gain>1)throw std::runtime_error("Invalid review gain");
  std::vector<std::unique_ptr<WaveReadAhead>> staged;
  orion::ClipSpec spec;spec.offset=std::nextafter(double(p.window.first)/p.rate,0.);spec.length=double(p.window.last-p.window.first)/p.rate;
  for(auto& path:p.paths)staged.push_back(std::make_unique<WaveReadAhead>(readThread,openReviewSource(p,path),spec));
  const juce::ScopedLock l(lock);if(!mixEditable()||!audioReady()||sampleRate!=p.rate)throw std::runtime_error("Audio device unavailable or session changed");
  resetLocked();reviewReaders=std::move(staged);reviewFirst=reviewFrame=p.window.first;reviewEnd=p.window.last;reviewGain=gain;reviewPlaying=true;
  setInfo("Direct synchronized take review; equal channel weights, no mix effects.");
 }
 struct ReductionInsertState {juce::PluginDescription description;juce::MemoryBlock state;float wet=1.f;};
 using ReductionChain=std::vector<ReductionInsertState>;
 ReductionChain captureReductionChain(int track){
  ReductionChain out;if(track==-1)return out;
  const juce::ScopedLock l(lock);
  if(!mixEditable()||transport||countIn.active||reviewPlaying||track<0||size_t(track)>=session.tracks.size())throw std::runtime_error("Stop transport and select a valid recording chain");
  for(auto& slot:channels[size_t(track)].rec){
   if(slot.deferred)throw std::runtime_error("Recording chain contains a deferred effect");
   if(!slot.instance)continue;
   if(!slot.ready||slot.description.isInstrument||slot.description.pluginFormatName!="VST3"||slot.audition.enabled)throw std::runtime_error("Recording chain contains an unavailable effect or active effect audition");
   orion::validateBounceInsert(slot.instance->getTotalNumInputChannels(),slot.instance->getTotalNumOutputChannels(),slot.instance->getLatencySamples(),slot.wet,!slot.automation.empty());
   ReductionInsertState p;p.description=slot.description;p.wet=slot.wet;slot.instance->getStateInformation(p.state);
   if(p.state.getSize()>orion::pluginRawStateLimit)throw std::runtime_error("Reduction insert state exceeds limit");out.push_back(std::move(p));
  }
  if(out.empty())throw std::runtime_error("Selected recording chain contains no loaded effects");return out;
 }
 struct OfflineReductionRack{
  struct Effect {std::unique_ptr<juce::AudioPluginInstance> plugin;int latency=0;float wet=1.f;orion::StereoDelay dry;};
  std::vector<Effect> effects;int latency=0;
  ~OfflineReductionRack(){for(auto& p:effects)try{p.plugin->releaseResources();}catch(...){}}
 };
 void prepareReductionRack(const ReductionChain& chain,OfflineReductionRack& rack,double rate,int block,const orion::BounceMix& mix){
  for(auto& state:chain){
   if(!juce::File::isAbsolutePath(state.description.fileOrIdentifier)||!juce::File(state.description.fileOrIdentifier).exists())throw std::runtime_error("Reduction plugin bundle unavailable");
   auto key=libraryKey(juce::File(state.description.fileOrIdentifier));beginLibraryLoad(key);try{identifyLibraryPlugin(key,state.description);
   juce::String error;auto p=formats.createPluginInstance(state.description,rate,block,error);if(!p)throw std::runtime_error("Cannot instantiate independent reduction effect: "+error.toStdString());
   auto layout=p->getBusesLayout();if(layout.inputBuses.isEmpty()||layout.outputBuses.isEmpty())throw std::runtime_error("Effect has no stereo main buses");
   for(int i=1;i<layout.inputBuses.size();i++)layout.inputBuses.set(i,juce::AudioChannelSet::disabled());for(int i=1;i<layout.outputBuses.size();i++)layout.outputBuses.set(i,juce::AudioChannelSet::disabled());layout.inputBuses.set(0,juce::AudioChannelSet::stereo());layout.outputBuses.set(0,juce::AudioChannelSet::stereo());
   if(!p->setBusesLayout(layout))throw std::runtime_error("Independent stereo reduction layout unsupported");
   if(state.state.getSize())p->setStateInformation(state.state.getData(),int(state.state.getSize()));
   p->setNonRealtime(true);p->setRateAndBufferSizeDetails(rate,block);p->prepareToPlay(rate,block);
   OfflineReductionRack::Effect effect;effect.plugin=std::move(p);effect.latency=effect.plugin->getLatencySamples();effect.wet=state.wet*mix.insertMix.at(rack.effects.size());
   orion::validateBounceInsert(effect.plugin->getTotalNumInputChannels(),effect.plugin->getTotalNumOutputChannels(),effect.latency,effect.wet,false);rack.latency=orion::appendBounceLatency(rack.latency,effect.latency);effect.dry.prepare(effect.latency);rack.effects.push_back(std::move(effect));finishLibraryLoad(key,orion::PluginResult::Ready,"Offline reduction effect prepared");
   }catch(const std::exception& e){finishLibraryLoad(key,orion::PluginResult::Failed,juce::String(e.what()));throw;}catch(...){finishLibraryLoad(key,orion::PluginResult::Failed,"Offline reduction setup failed");throw;}
  }
 }
 float processTapeReduction(const std::vector<int>& positions,int destination,bool mono,const orion::BounceMix& mix,juce::AudioFormatWriter* writer=nullptr,const ReductionChain* frozen=nullptr,int* latencyOut=nullptr){
  if(!mixEditable()||transport||countIn.active||reviewPlaying)throw std::runtime_error("Stop transport before measuring or rendering");
  orion::validateBounceMix(mix);double rate=sampleRate;auto frames=uint64_t(std::floor(session.bars*16*15./session.bpm*rate));
  auto indices=orion::bounceTakeIndices(tapeSheet,session.tracks.size(),positions,destination,audioClips,rate,frames);
  std::vector<std::unique_ptr<juce::AudioFormatReader>> readers;
  for(auto i:indices){auto reader=openWave(juce::File(juce::String(audioClips[i].spec.path)));if(reader->numChannels!=2||reader->sampleRate!=rate||uint64_t(reader->lengthInSamples)!=frames)throw std::runtime_error("Bounce source WAV format changed");readers.push_back(std::move(reader));}
  auto chain=frozen?ReductionChain{}:captureReductionChain(mix.recordingChain);OfflineReductionRack rack;const int block=std::clamp(maxBlock,1,8192);prepareReductionRack(frozen?*frozen:chain,rack,rate,block,mix);if(latencyOut)*latencyOut=rack.latency;
  juce::AudioBuffer<float> sum(2,block),scratch(2,block),dry(2,block);float peak=0;const auto total=frames+uint64_t(rack.latency);
  for(uint64_t pos=0;pos<total;){int n=int(std::min<uint64_t>(uint64_t(block),total-pos));if(pos<frames)n=int(std::min<uint64_t>(uint64_t(n),frames-pos));sum.clear();
   if(pos<frames)for(size_t j=0;j<readers.size();j++){auto& strip=mix.strips.at(size_t(audioClips[indices[j]].spec.track));if(strip.mute)continue;if(!readers[j]->read(&scratch,0,n,juce::int64(pos),true,true))throw std::runtime_error("Bounce source read failed");orion::mixBounceBlock(sum.getWritePointer(0),sum.getWritePointer(1),scratch.getReadPointer(0),scratch.getReadPointer(1),n,readers.size(),mono,strip,mix.masterDb);}
   float* pointers[]={sum.getWritePointer(0),sum.getWritePointer(1)};juce::AudioBuffer<float> work(pointers,2,n);
   for(auto& effect:rack.effects){auto& p=*effect.plugin;auto check=[&]{orion::validateBounceInsert(p.getTotalNumInputChannels(),p.getTotalNumOutputChannels(),p.getLatencySamples(),effect.wet,false);if(p.getLatencySamples()!=effect.latency)throw std::runtime_error("Reduction plugin latency changed during render");};check();
    for(int c=0;c<2;c++)dry.copyFrom(c,0,work,c,0,n);effect.dry.process(dry.getWritePointer(0),dry.getWritePointer(1),n);
    if(effect.wet>0){juce::MidiBuffer midi;p.processBlock(work,midi);check();orion::bouncePeak(work.getReadPointer(0),work.getReadPointer(1),n);}
    orion::blendBounceInsert(work.getWritePointer(0),work.getWritePointer(1),dry.getReadPointer(0),dry.getReadPointer(1),n,effect.wet);}
   work.applyGain(std::pow(10.f,mix.outputDb/20.f));
   if(mono&&!rack.effects.empty())for(int i=0;i<n;i++){float m=(pointers[0][i]+pointers[1][i])*.5f;pointers[0][i]=pointers[1][i]=m;}
   auto window=orion::bounceOutputWindow(pos,n,frames,rack.latency);
   if(window.count){peak=std::max(peak,orion::bouncePeak(sum.getReadPointer(0)+window.offset,sum.getReadPointer(1)+window.offset,window.count));
    if(writer){if(peak>1.f)throw std::runtime_error("Reduction exceeds full scale; lower output or source trim");if(!writer->writeFromAudioSampleBuffer(sum,window.offset,window.count))throw std::runtime_error("Bounce WAV write failed");}}pos+=uint64_t(n);}
  return peak;
 }
 void renderTapeBounce(const std::vector<int>& positions,int destination,bool mono,const juce::File& parent,bool audition,const orion::BounceMix& mix){
  if(!mixEditable()||transport||countIn.active||reviewPlaying||!parent.isDirectory())throw std::runtime_error("Stop transport and choose an existing output folder");
  double rate=sampleRate;auto frames=uint64_t(std::floor(session.bars*16*15./session.bpm*rate));
  auto indices=orion::bounceTakeIndices(tapeSheet,session.tracks.size(),positions,destination,audioClips,rate,frames);
  auto frozen=captureReductionChain(mix.recordingChain);auto measured=processTapeReduction(positions,destination,mono,mix,nullptr,&frozen);if(measured>1.f)throw std::runtime_error("Reduction would clip; lower master trim or source levels");
  auto free=parent.getBytesFreeOnVolume();if(free>=0&&uint64_t(free)<frames*6+65536)throw std::runtime_error("Insufficient disk space");
  auto folder=parent.getChildFile("ORION Bounce "+juce::Uuid().toString().substring(0,12));if(folder.exists()||!folder.createDirectory().wasOk())throw std::runtime_error("Cannot create bounce archive");
  auto file=folder.getChildFile("Tape "+juce::String(destination)+" - reduction.wav");juce::TemporaryFile temp(file);
  std::unique_ptr<juce::OutputStream> stream=temp.getFile().createOutputStream();if(!stream)throw std::runtime_error("Cannot open bounce output");
  juce::WavAudioFormat format;auto writer=format.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));if(!writer)throw std::runtime_error("Cannot create bounce writer");
  int latency=0;auto peak=processTapeReduction(positions,destination,mono,mix,writer.get(),&frozen,&latency);writer.reset();
  auto verifyStream=temp.getFile().createInputStream();if(!verifyStream)throw std::runtime_error("Cannot verify bounce WAV");
  std::unique_ptr<juce::AudioFormatReader> verify(format.createReaderFor(verifyStream.release(),true));if(!verify||verify->numChannels!=2||verify->sampleRate!=rate||uint64_t(verify->lengthInSamples)!=frames)throw std::runtime_error("Bounce verification failed");verify.reset();
  auto manifest=orion::bounceMixManifest(audioClips,indices,tapeSheet,destination,rate,frames,mono,mix,peak);manifest+="Compensated latency "+std::to_string(latency)+" samples / fixed recording length\n";for(size_t i=0;i<frozen.size();i++){auto& p=frozen[i];auto name="Insert "+juce::String(int(i+1));auto xml=p.description.createXml();if(!xml||!folder.getChildFile(name+".xml").replaceWithText(xml->toString()))throw std::runtime_error("Cannot archive reduction plugin descriptor");auto stateFile=folder.getChildFile(name+".state");if(!stateFile.replaceWithText(p.state.toBase64Encoding()+"\n"))throw std::runtime_error("Cannot archive reduction plugin state");manifest+="Insert "+std::to_string(i+1)+" / "+p.description.name.toStdString()+" / effective wet "+std::to_string(p.wet*mix.insertMix.at(i))+" / "+name.toStdString()+".xml / "+name.toStdString()+".state\n";}
  auto recipe=folder.getChildFile("Source provenance.orion-bounce");if(!recipe.replaceWithData(manifest.data(),manifest.size()))throw std::runtime_error("Cannot write bounce provenance");
  if(file.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize bounce WAV");
  appendSessionEvent("Tape reduction archived: "+folder.getFileName().toStdString()+" / destination "+std::to_string(destination));
  setInfo("Bounce archived; original recordings and tape assignments unchanged. "+file.getFullPathName());
  if(audition){try{ReviewPlan p;p.rate=rate;p.frames=frames;p.paths.push_back(file.getFullPathName().toStdString());p.window.first=0;p.window.last=frames;startBatchReview(p,1.f);setInfo("Auditioning archived bounce: "+file.getFullPathName());}catch(const std::exception& e){setInfo("Bounce saved; audition unavailable: "+juce::String(e.what()));}}
 }
 struct ReductionPreview {
  juce::File folder;std::array<juce::File,2> files;std::array<double,2> rms{};std::array<float,2> gains{1,1};double rate=0;uint64_t frames=0;
  ~ReductionPreview(){if(folder!=juce::File())folder.deleteRecursively();}
 };
 std::shared_ptr<ReductionPreview> playingReductionPreview;
 std::shared_ptr<ReductionPreview> prepareReductionPreview(const std::vector<int>& positions,int destination,bool mono,const orion::BounceMix& mix){
  if(!mixEditable()||transport||countIn.active||reviewPlaying)throw std::runtime_error("Stop playback before preparing the audition");
  auto frozen=captureReductionChain(mix.recordingChain);auto p=std::make_shared<ReductionPreview>();p->rate=sampleRate;p->frames=uint64_t(std::floor(session.bars*16*15./session.bpm*p->rate));
  auto parent=juce::File::getSpecialLocation(juce::File::tempDirectory);auto free=parent.getBytesFreeOnVolume();if(free>=0&&uint64_t(free)<p->frames*12+65536)throw std::runtime_error("Insufficient temporary disk space");
  auto folder=parent.getChildFile("ORION Reduction Audition "+juce::Uuid().toString());if(folder.exists()||!folder.createDirectory().wasOk())throw std::runtime_error("Cannot create temporary audition directory");p->folder=folder;
  for(int i=0;i<2;i++){
   p->files[i]=folder.getChildFile(i==0?"A - clean.wav":"B - processed.wav");
   std::unique_ptr<juce::OutputStream> stream=p->files[i].createOutputStream();if(!stream)throw std::runtime_error("Cannot create audition WAV");
   juce::WavAudioFormat format;auto writer=format.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(p->rate).withNumChannels(2).withBitsPerSample(24));if(!writer)throw std::runtime_error("Cannot create audition writer");
   auto version=mix;ReductionChain empty;if(i==0){version.recordingChain=-1;version.insertMix={0,0,0,0};}
   processTapeReduction(positions,destination,mono,version,writer.get(),i==0?&empty:&frozen);writer.reset();
   auto reader=openWave(p->files[i]);if(reader->numChannels!=2||reader->sampleRate!=p->rate||uint64_t(reader->lengthInSamples)!=p->frames)throw std::runtime_error("Audition WAV verification failed");
   juce::AudioBuffer<float> buffer(2,8192);orion::ReductionRms rms;
   for(uint64_t pos=0;pos<p->frames;){int n=int(std::min<uint64_t>(8192,p->frames-pos));if(!reader->read(&buffer,0,n,juce::int64(pos),true,true))throw std::runtime_error("Cannot measure audition WAV");rms.add(buffer.getReadPointer(0),buffer.getReadPointer(1),n);pos+=uint64_t(n);}
   p->rms[i]=rms.rms();
  }
  p->gains=orion::reductionMatch(p->rms[0],p->rms[1]);return p;
 }
 void playReductionPreview(const std::shared_ptr<ReductionPreview>& p,int version,bool matched){
  if(!p||version<0||version>1||sampleRate!=p->rate||!mixEditable())throw std::runtime_error("Audition unavailable; prepare again");
  ReviewPlan plan;plan.rate=p->rate;plan.frames=p->frames;plan.paths.push_back(p->files[size_t(version)].getFullPathName().toStdString());plan.window.first=0;plan.window.last=p->frames;
  startBatchReview(plan,matched?p->gains[size_t(version)]:1.f);playingReductionPreview=p;
  setInfo(juce::String(version?"Reduction B / processed":"Reduction A / clean")+(matched?" / RMS matched (attenuation only)":" / original level"));
 }
 struct GenerationEntry {juce::File folder,wave;orion::BounceArchiveHeader header;juce::String manifest;};
 GenerationEntry readGeneration(const juce::File& folder){
  auto file=folder.getChildFile("Source provenance.orion-bounce");if(!file.existsAsFile()||file.getSize()<1||file.getSize()>256*1024)throw std::runtime_error("Missing or oversized reduction manifest");
  auto manifest=file.loadFileAsString();auto header=orion::readBounceArchiveHeader(manifest.toStdString());auto wave=folder.getChildFile(juce::String(orion::bounceArchiveWaveName(header)));
  auto reader=openWave(wave);if(reader->sampleRate!=header.rate||uint64_t(reader->lengthInSamples)!=header.frames||reader->numChannels!=2||reader->bitsPerSample!=24)throw std::runtime_error("Archived WAV does not match its manifest");
  return {folder,wave,header,manifest};
 }
 ReviewPlan generationReviewPlan(const GenerationEntry& entry){
  auto current=readGeneration(entry.folder);if(current.header.rate!=entry.header.rate||current.header.frames!=entry.header.frames||current.wave!=entry.wave||current.manifest!=entry.manifest)throw std::runtime_error("Archive changed; reopen generation library");
  if(sampleRate!=current.header.rate)throw std::runtime_error("Set the audio device to the archive sample rate before audition");
  ReviewPlan p;p.rate=current.header.rate;p.frames=current.header.frames;p.window.first=0;p.window.last=p.frames;p.paths.push_back(current.wave.getFullPathName().toStdString());return p;
 }
 void importGeneration(const GenerationEntry& entry,int target,bool allocate,bool reclaim){
  if(!mixEditable()||transport||countIn.active||reviewPlaying)throw std::runtime_error("Stop playback and finish recording before importing");
  if(target<0||size_t(target)>=session.tracks.size()||audioClips.size()>=orion::clipLimit)throw std::runtime_error("Invalid import channel or no clip capacity");
  auto current=readGeneration(entry.folder);if(current.manifest!=entry.manifest||current.wave!=entry.wave)throw std::runtime_error("Archive changed; reopen library");
  auto expected=uint64_t(std::floor(session.bars*16*15./session.bpm*sampleRate));if(current.header.rate!=sampleRate||current.header.frames!=expected)throw std::runtime_error("Reduction must match current session duration and device sample rate");
  if(reclaim&&!allocate)throw std::runtime_error("Reclamation requires assigning the destination tape position");
  orion::ClipSpec spec;spec.track=target;spec.step=0;spec.path=current.wave.getFullPathName().toStdString();spec.length=double(expected)/sampleRate;spec.take=true;spec.active=false;spec.date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();
  spec.provenance=("Tape reduction / "+current.folder.getFileName().toStdString()).substr(0,1024);spec.comment="Original lineage in Source provenance.orion-bounce";
  for(auto& c:audioClips)if(c.spec.track==target&&c.spec.path==spec.path)throw std::runtime_error("This generation is already imported on the selected channel");
  orion::validateClip(spec,int(session.tracks.size()),session.bars*16,session.bpm);auto clip=loadClip(spec,0);auto nextSheet=tapeSheet;
  if(allocate){auto sources=reclaim?orion::readBounceArchiveSources(current.manifest.toStdString()):std::vector<orion::BounceArchiveSource>{};nextSheet=orion::planGenerationImport(tapeSheet,session.tracks.size(),target,current.header.destination,sources,clipSpecs(),reclaim);}
  {const juce::ScopedLock l(lock);audioClips.push_back(std::move(clip));tapeSheet=nextSheet;++clipRevision;}
  chosenTrack=target;updateTracks();appendSessionEvent("Imported inactive tape reduction on channel "+std::to_string(target+1)+(reclaim?" / matching source allocations released (audio unchanged)":""));
  setInfo("Reduction imported inactive. Activate in Takes / comp; mute original sources separately if desired. No original audio changed.");
 }
 struct GenerationSwitch {orion::GenerationPlayback original,reduced;uint64_t revision=0;bool reducedOn=true;std::string name,date;};
 std::optional<GenerationSwitch> generationSwitch;orion::GenerationHistory generationHistory;uint64_t generationHistoryRevision=0;std::vector<orion::ClipSpec> generationClipRefs;
 orion::GenerationPlayback generationPlayback()const{
  orion::GenerationPlayback p;p.sheet=tapeSheet;for(size_t i=0;i<session.tracks.size();i++){p.mute[i]=channels[i].mix.mute;p.solo[i]=channels[i].mix.solo;p.committed[i]=channels[i].committed;}for(auto& clip:audioClips)p.active.push_back(clip.spec.active);return p;
 }
 bool historyCurrent(){
  if(generationHistory.nodes.empty()||generationHistory.selected>=generationHistory.nodes.size())return false;
  if(generationHistoryRevision!=clipRevision){try{auto specs=clipSpecs();auto remapped=orion::remapGenerationHistory(generationHistory,generationClipRefs,specs,session.tracks.size(),generationPlayback());generationHistory=std::move(remapped);generationClipRefs=std::move(specs);generationHistoryRevision=clipRevision;generationSwitch.reset();}catch(...){return false;}}
  return orion::sameGenerationPlayback(generationPlayback(),generationHistory.nodes[generationHistory.selected].state);
 }
 void applyGenerationPlayback(const orion::GenerationPlayback& p){
  if(p.active.size()!=audioClips.size())throw std::runtime_error("Take list changed");
  orion::validateTapeSheet(p.sheet,session.tracks.size());auto prior=generationPlayback();auto next=audioClips;
  for(size_t i=0;i<next.size();i++)if(next[i].spec.active!=p.active[i]){auto& c=next[i];if(!c.spec.take)throw std::runtime_error("Cannot change non-take activation");if(p.active[i]){c.unloadToDisk();verifyDiskClip(c);c.spec.active=true;}else{c.spec.active=false;c.archive();}}
  auto flags=[&](const orion::GenerationPlayback& state){tapeSheet=state.sheet;for(size_t i=0;i<session.tracks.size();i++){channels[i].mix.mute=state.mute[i];channels[i].mix.solo=state.solo[i];channels[i].committed=state.committed[i];}};
  audioClips.swap(next);flags(p);try{rebuildLocked();}catch(...){audioClips.swap(next);flags(prior);try{rebuildLocked();}catch(...){}throw;}
 }
 void commitGeneration(const GenerationEntry& entry,int target,bool reclaim){
  if(!mixEditable()||transport||countIn.active||reviewPlaying)throw std::runtime_error("Stop playback before reversible commitment");
  if(target<0||size_t(target)>=session.tracks.size()||audioClips.size()>=orion::clipLimit)throw std::runtime_error("Invalid spare channel or no clip capacity");
  if(!generationHistory.nodes.empty()&&!historyCurrent())throw std::runtime_error("History is stale; use Generation history to discard its snapshots explicitly before a new commitment");
  auto current=readGeneration(entry.folder);if(current.manifest!=entry.manifest||current.wave!=entry.wave)throw std::runtime_error("Archive changed; reopen library");
  auto expected=uint64_t(std::floor(session.bars*16*15./session.bpm*sampleRate));if(current.header.rate!=sampleRate||current.header.frames!=expected)throw std::runtime_error("Reduction must match project length and device rate");
  auto sources=orion::readBounceArchiveSources(current.manifest.toStdString());
  orion::ClipSpec spec;spec.track=target;spec.path=current.wave.getFullPathName().toStdString();spec.length=double(expected)/sampleRate;spec.take=true;spec.active=false;spec.date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();spec.provenance=("Tape reduction / "+current.folder.getFileName().toStdString()).substr(0,1024);spec.comment="Reversible tape commitment; original lineage in archive";
  orion::validateClip(spec,int(session.tracks.size()),session.bars*16,session.bpm);auto clip=loadClip(spec,0);
  {const juce::ScopedLock l(lock);
   if(hasInstrument(channels[size_t(target)])||std::any_of(session.notes.begin(),session.notes.end(),[&](const auto& n){return n.track==target;}))throw std::runtime_error("Choose an empty spare channel without instruments or MIDI notes");
   auto routes=instrumentRoutes();for(size_t i=0;i<session.tracks.size();i++)if(int(i)!=target&&(routes[i][size_t(target)]||routes[size_t(target)][i]))throw std::runtime_error("Spare channel has linked recording routes; choose an isolated channel");
   auto original=generationPlayback();original.active.push_back(false);auto specs=clipSpecs();specs.push_back(spec);
   auto reduced=orion::planReducedPlayback(original,session.tracks.size(),target,current.header.destination,specs.size()-1,sources,specs,reclaim);
   auto nextHistory=orion::appendGenerationNode(generationHistory,original,reduced,current.folder.getFileName().toStdString().substr(0,160),spec.date,session.tracks.size(),specs);
   auto mix=currentMix();auto& parent=nextHistory.nodes[size_t(nextHistory.nodes.back().parent)];if(!parent.mix)parent.mix=orion::generationMixForPlayback(mix,parent.state,session.tracks.size());nextHistory.nodes.back().mix=orion::generationMixForPlayback(mix,reduced,session.tracks.size());
   audioClips.push_back(std::move(clip));try{applyGenerationPlayback(reduced);}catch(...){audioClips.pop_back();throw;}
   generationSwitch=GenerationSwitch{std::move(original),std::move(reduced),++clipRevision,true,current.folder.getFileName().toStdString().substr(0,160),spec.date};generationHistory=std::move(nextHistory);generationHistoryRevision=clipRevision;generationClipRefs=clipSpecs();
  }
  chosenTrack=target;updateTracks();appendSessionEvent("Reversible reduction committed / channel "+std::to_string(target+1));setInfo("Reduced playback active; original takes retained. Restore original in generation library.");
 }
 void recallGeneration(bool reduced){
  if(!mixEditable()||transport||countIn.active||reviewPlaying)throw std::runtime_error("Stop playback before changing recording generation");
  {const juce::ScopedLock l(lock);if(!generationSwitch||generationSwitch->revision!=clipRevision)throw std::runtime_error("No current reversible commitment; take list or project changed");
   auto& s=*generationSwitch;auto& current=s.reducedOn?s.reduced:s.original;
   if(!orion::sameGenerationPlayback(generationPlayback(),current))throw std::runtime_error("Playback or tape allocation changed; restore manually rather than overwrite edits");
   if(s.reducedOn==reduced)return;
   // Recheck the spare channel's isolation before reactivating its reduction.
   if(reduced){auto routes=instrumentRoutes();for(size_t i=0;i<session.tracks.size();i++)if(!s.original.committed[i]&&s.reduced.committed[i])for(size_t j=0;j<session.tracks.size();j++)if(i!=j&&(routes[i][j]||routes[j][i]))throw std::runtime_error("Reduction channel routing changed; recall refused");}
   auto& destination=reduced?s.reduced:s.original;for(size_t i=0;i<audioClips.size();i++)if(destination.active[i]&&audioClips[i].spec.take)verifyDiskClip(audioClips[i]);applyGenerationPlayback(destination);s.reducedOn=reduced;s.revision=++clipRevision;for(size_t i=0;i<generationHistory.nodes.size();i++)if(orion::sameGenerationPlayback(destination,generationHistory.nodes[i].state)){generationHistory.selected=i;generationHistoryRevision=clipRevision;break;}
  }
  refreshMixer();appendSessionEvent(reduced?"Recalled reduced playback":"Restored original multitrack playback");setInfo(reduced?"Reduced playback restored.":"Original multitrack playback and tape sheet restored; reduction retained inactive.");
 }
 void recallHistoryNode(size_t index,bool withMix){
  if(!mixEditable()||transport||countIn.active||reviewPlaying)throw std::runtime_error("Stop playback before recalling a generation");
  {const juce::ScopedLock l(lock);if(!historyCurrent()||index>=generationHistory.nodes.size())throw std::runtime_error("Generation history is stale or unavailable");
   auto& state=generationHistory.nodes[index].state;auto prior=generationPlayback();auto routes=instrumentRoutes();
   for(size_t i=0;i<session.tracks.size();i++)if(prior.committed[i]!=state.committed[i])for(size_t j=0;j<session.tracks.size();j++)if(i!=j&&(routes[i][j]||routes[j][i]))throw std::runtime_error("Changed channel has linked routes; recall refused");
   for(size_t i=0;i<audioClips.size();i++)if(state.active[i]&&audioClips[i].spec.take)verifyDiskClip(audioClips[i]);
   auto& node=generationHistory.nodes[index];if(withMix&&node.mix)orion::validateGenerationMix(*node.mix,state,session.tracks.size());
   applyGenerationPlayback(state);if(withMix&&node.mix){recordMixEdit();applyMix(*node.mix);}generationHistory.selected=index;generationHistoryRevision=++clipRevision;generationSwitch.reset();
  }
  refreshMixer();appendSessionEvent("Recalled generation history node "+std::to_string(index+1));setInfo("Recording generation recalled; audio assets unchanged.");
 }
 static juce::File generationEquipmentDirectory(){return studioProfileDirectory().getChildFile("Generation equipment");}
 std::string generationEquipmentAction(int index,int operation){
  if(!mixEditable()||transport||countIn.active||reviewPlaying||!historyCurrent()||index<0||size_t(index)>=generationHistory.nodes.size())throw std::runtime_error("Stop playback and select a valid current history");
  auto& n=generationHistory.nodes[size_t(index)];
  if(operation==2){n.equipmentPath.clear();appendSessionEvent("Detached generation equipment snapshot; file retained");return {};}
  if(size_t(index)!=generationHistory.selected)throw std::runtime_error("Recall this recording generation before capturing or restoring equipment");
  auto dir=generationEquipmentDirectory();if(!dir.createDirectory().wasOk())throw std::runtime_error("Cannot create equipment directory");
  auto current=captureRack();auto backup=orion::writeGenerationEquipment(orion::generationEquipmentSnapshot(current));
  auto save=[&](const std::string& bytes,const juce::String& label){auto file=dir.getChildFile(label+" "+juce::Uuid().toString()+".orion-equipment");juce::TemporaryFile temp(file);if(file.exists()||!temp.getFile().replaceWithData(bytes.data(),bytes.size())||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot save equipment snapshot");return file;};
  if(operation==0){auto path=save(backup,"Generation").getFullPathName().toStdString();if(path.size()>4096)throw std::runtime_error("Equipment path too long");n.equipmentPath=path;appendSessionEvent("Captured generation equipment");return path;}
  if(operation!=1||n.equipmentPath.empty())throw std::runtime_error("No equipment snapshot attached");
  auto path=n.equipmentPath;juce::String absolute(path);if(!juce::File::isAbsolutePath(absolute))throw std::runtime_error("Equipment snapshot path must be absolute");juce::File file(absolute);
  juce::MemoryBlock bytes;if(!file.existsAsFile()||file.getSize()>orion::rackMaxBytes||!file.loadFileAsData(bytes))throw std::runtime_error("Equipment snapshot missing or unreadable");
  auto equipment=orion::readGenerationEquipment(std::string(static_cast<const char*>(bytes.getData()),bytes.getSize()));auto next=orion::applyGenerationEquipment(equipment,current);
  auto previous=save(backup,"Before recall");restoreRackData(std::move(next),false,true);
  appendSessionEvent("Recalled generation equipment; backup "+previous.getFileName().toStdString());setInfo("Equipment recalled; previous setup saved. Review routing before playback.");return path;
 }
 std::string generationEquipmentInspection(const orion::GenerationNode& node,const orion::Rack& current,std::optional<orion::Rack>& result){
  if(node.equipmentPath.empty())return "No linked equipment snapshot.\n";
  try{juce::String path(node.equipmentPath);if(!juce::File::isAbsolutePath(path))throw std::runtime_error("Non-absolute snapshot path");juce::File file(path);juce::MemoryBlock bytes;
   if(!file.existsAsFile()||file.getSize()>orion::rackMaxBytes||!file.loadFileAsData(bytes))throw std::runtime_error("Snapshot missing or unreadable");
   auto eq=orion::readGenerationEquipment(std::string(static_cast<const char*>(bytes.getData()),bytes.getSize()));orion::applyGenerationEquipment(eq,current);
   std::ostringstream o;o<<eq.plugins.size()<<" saved plugin slots; descriptors checked without instantiation.\n";int unavailable=0;
   for(auto& p:eq.plugins){auto xml=juce::parseXML(juce::String::fromUTF8(p.description.data(),int(p.description.size())));juce::PluginDescription desc;
    if(!xml||!desc.loadFromXml(*xml)||desc.pluginFormatName!="VST3"){++unavailable;o<<"Invalid VST3 descriptor at track "<<p.track<<" / slot "<<p.slot<<"\n";continue;}
    juce::File bundle(desc.fileOrIdentifier);if(!juce::File::isAbsolutePath(desc.fileOrIdentifier)||!bundle.exists()||library.blocked(libraryKey(bundle))||!libraryWritable||pluginRecoveryPending){++unavailable;o<<"Missing or blocked: "<<desc.name.toStdString()<<"\n";}
   }
   o<<unavailable<<" unavailable or blocked slots. File presence is not a compatibility guarantee.\n";result=std::move(eq);return o.str();
  }catch(const std::exception& e){return std::string("Equipment inspection failed: ")+e.what()+"\n";}
 }
 void showProductionComparison(){
  if(!mixEditable()||!historyCurrent()){setInfo("A current recording history is required.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=std::make_shared<uint64_t>(clipRevision);
  struct Panel final:juce::Component{
   juce::ComboBox a,b;juce::TextEditor report;juce::Label status;juce::TextButton compare{"Compare snapshots"},recallA{"Recall A"},recallB{"Recall B"};juce::ToggleButton mixer{"Include saved mixer"};std::function<std::string(int,int)> inspect;std::function<void(int,bool)> recall;
   Panel(const orion::GenerationHistory& h,std::function<std::string(int,int)> fn,std::function<void(int,bool)> act):inspect(std::move(fn)),recall(std::move(act)){
    for(auto* c:std::array<juce::Component*,8>{&a,&b,&report,&status,&compare,&recallA,&recallB,&mixer})addAndMakeVisible(*c);
    for(size_t i=0;i<h.nodes.size();i++){auto name=juce::String(int(i+1))+" / "+juce::String(h.nodes[i].name);a.addItem(name,int(i+1));b.addItem(name,int(i+1));}
    a.setSelectedId(1,juce::dontSendNotification);b.setSelectedId(int(h.selected+1),juce::dontSendNotification);mixer.setToggleState(true,juce::dontSendNotification);report.setMultiLine(true);report.setReadOnly(true);report.setScrollbarsShown(true);
    auto refresh=[this]{try{report.setText(juce::String(inspect(a.getSelectedId()-1,b.getSelectedId()-1)),false);status.setText("Read-only inspection; equipment recall remains separate.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};compare.onClick=refresh;a.onChange=refresh;b.onChange=refresh;
    auto use=[this](int i){try{recall(i,mixer.getToggleState());status.setText("Recording state recalled; equipment unchanged.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};recallA.onClick=[this,use]{use(a.getSelectedId()-1);};recallB.onClick=[this,use]{use(b.getSelectedId()-1);};setSize(940,650);refresh();
   }
   void resized()override{auto r=getLocalBounds().reduced(14);auto top=r.removeFromTop(36);a.setBounds(top.removeFromLeft(top.getWidth()/2).reduced(2));b.setBounds(top.reduced(2));auto row=r.removeFromTop(38);compare.setBounds(row.removeFromLeft(220).reduced(2));recallA.setBounds(row.removeFromLeft(140).reduced(2));recallB.setBounds(row.removeFromLeft(140).reduced(2));mixer.setBounds(row.reduced(2));status.setBounds(r.removeFromBottom(35));report.setBounds(r.reduced(2));}
  };
  auto panel=std::make_unique<Panel>(generationHistory,[safe,revision](int a,int b){
   if(!safe||safe->clipRevision!=*revision||!safe->historyCurrent()||a<0||b<0||size_t(a)>=safe->generationHistory.nodes.size()||size_t(b)>=safe->generationHistory.nodes.size())throw std::runtime_error("History changed; reopen comparison");
   auto& x=safe->generationHistory.nodes[size_t(a)];auto& y=safe->generationHistory.nodes[size_t(b)];std::vector<std::string> names;for(size_t i=0;i<safe->session.tracks.size();i++)names.push_back(i<safe->trackNames.size()?safe->trackNames[i]:"Channel "+std::to_string(i+1));
   auto text=orion::productionComparison(x,y,safe->clipSpecs(),names);
   // Identity-only rack: no plugin capture, transport reset or live state mutation.
   orion::Rack identity;identity.session=safe->session;identity.channels.resize(names.size());for(size_t i=0;i<names.size();i++){identity.channels[i].name=names[i];if(i<safe->trackIds.size())identity.channels[i].id=safe->trackIds[i];}
   std::optional<orion::Rack> ea,eb;text+="\nEQUIPMENT A\n"+safe->generationEquipmentInspection(x,identity,ea)+"\nEQUIPMENT B\n"+safe->generationEquipmentInspection(y,identity,eb);
   if(ea&&eb)text+="\nEQUIPMENT DIFFERENCES\n"+orion::equipmentComparison(*ea,*eb);return text;
  },[safe,revision](int i,bool mix){if(!safe||safe->clipRevision!=*revision||i<0)throw std::runtime_error("History changed; reopen comparison");safe->recallHistoryNode(size_t(i),mix);*revision=safe->clipRevision;});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION production comparison";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showGenerationHistory(){
  if(!mixEditable()){setInfo("Open a project and finish recording first.");return;}auto safe=juce::Component::SafePointer<Player>(this);auto revision=std::make_shared<uint64_t>(clipRevision);auto valid=historyCurrent();
  struct Panel final:juce::Component{
   orion::GenerationHistory history;juce::ComboBox choice;juce::TextEditor report,name,notes;juce::Label status;juce::TextButton recall{"Recall selected generation"},discard{"Discard history snapshots"},save{"Save name / notes"},saveMix{"Capture current mix"},clearMix{"Remove saved mix"},captureEquipment{"Capture equipment"},recallEquipment{"Recall equipment"},detachEquipment{"Detach equipment"},compareProduction{"Compare productions"};juce::ToggleButton confirm{"Confirm discard (keeps audio)"},withMix{"Recall saved mixer"};std::function<void(int,bool)> action;std::function<std::optional<orion::MixState>(int,bool)> editMix;std::function<std::string(int,int)> equipmentAction;std::function<void()> openComparison;std::function<void(int,std::string,std::string)> edit;
   Panel(orion::GenerationHistory h,bool valid,std::function<void(int,bool)> fn,std::function<void(int,std::string,std::string)> ed,std::function<std::optional<orion::MixState>(int,bool)> mx,std::function<std::string(int,int)> eq,std::function<void()> cmp):history(std::move(h)),action(std::move(fn)),editMix(std::move(mx)),equipmentAction(std::move(eq)),openComparison(std::move(cmp)),edit(std::move(ed)){
    for(auto* c:std::array<juce::Component*,16>{&choice,&report,&status,&recall,&discard,&confirm,&name,&notes,&save,&saveMix,&clearMix,&withMix,&captureEquipment,&recallEquipment,&detachEquipment,&compareProduction})addAndMakeVisible(*c);
    report.setMultiLine(true);report.setReadOnly(true);report.setScrollbarsShown(true);notes.setMultiLine(true);notes.setScrollbarsShown(true);name.setTextToShowWhenEmpty("Generation name",juce::Colours::grey);notes.setTextToShowWhenEmpty("Engineer's notes / production decisions",juce::Colours::grey);
    choice.onChange=[this]{load();};compareProduction.setEnabled(valid);compareProduction.onClick=[this]{openComparison();};refresh(int(history.selected));recall.setEnabled(valid);save.setEnabled(valid);saveMix.setEnabled(valid);clearMix.setEnabled(valid);captureEquipment.setEnabled(valid);recallEquipment.setEnabled(valid);detachEquipment.setEnabled(valid);withMix.setToggleState(true,juce::dontSendNotification);discard.setEnabled(false);confirm.setEnabled(!history.nodes.empty());confirm.onClick=[this]{discard.setEnabled(confirm.getToggleState());};
    status.setText(valid?"Select a named generation; stop transport before recall.":history.nodes.empty()?"No history yet.":"History stale: discard snapshots explicitly to start again.",juce::dontSendNotification);
    recall.onClick=[this]{try{int i=choice.getSelectedId()-1;if(i<0)return;action(i,withMix.getToggleState());history.selected=size_t(i);refresh(i);status.setText(withMix.getToggleState()&&history.nodes[size_t(i)].mix?"Generation and mixer recalled.":"Generation recalled; mixer levels retained.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    save.onClick=[this]{try{int i=choice.getSelectedId()-1;if(i<0)return;auto n=name.getText().trim().toStdString(),v=notes.getText().toStdString();edit(i,n,v);orion::editGenerationMetadata(history,size_t(i),n,v);refresh(i);status.setText("Generation notes saved in project.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    auto mixAction=[this](bool capture){try{int i=choice.getSelectedId()-1;if(i<0)return;history.nodes[size_t(i)].mix=editMix(i,capture);refresh(i);status.setText(capture?"Mixer snapshot captured.":"Mixer snapshot removed; recordings unchanged.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};saveMix.onClick=[mixAction]{mixAction(true);};clearMix.onClick=[mixAction]{mixAction(false);};
    auto equipment=[this](int op){try{int i=choice.getSelectedId()-1;if(i<0)return;history.nodes[size_t(i)].equipmentPath=equipmentAction(i,op);refresh(i);status.setText(op==0?"Equipment snapshot saved.":op==1?"Equipment recalled; previous setup backed up.":"Equipment detached; snapshot file retained.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};captureEquipment.onClick=[equipment]{equipment(0);};recallEquipment.onClick=[equipment]{equipment(1);};detachEquipment.onClick=[equipment]{equipment(2);};
    discard.onClick=[this]{try{if(!confirm.getToggleState())return;action(-1,false);history={};refresh(-1);recall.setEnabled(false);save.setEnabled(false);saveMix.setEnabled(false);clearMix.setEnabled(false);captureEquipment.setEnabled(false);recallEquipment.setEnabled(false);detachEquipment.setEnabled(false);discard.setEnabled(false);confirm.setEnabled(false);status.setText("History snapshots discarded; all audio retained.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};setSize(790,670);
   }
   void load(){int i=choice.getSelectedId()-1;if(i<0||size_t(i)>=history.nodes.size()){name.clear();notes.clear();return;}name.setText(juce::String(history.nodes[size_t(i)].name),false);notes.setText(juce::String(history.nodes[size_t(i)].notes),false);}
   void refresh(int selected){choice.clear(juce::dontSendNotification);juce::String text;
    for(size_t i=0;i<history.nodes.size();i++){auto& n=history.nodes[i];int depth=0;for(int p=n.parent;p>=0;p=history.nodes[size_t(p)].parent)depth++;auto title=juce::String(int(i+1))+" / "+juce::String(n.name);choice.addItem(title,int(i+1));text+=juce::String::repeatedString("    ",depth)+title+" | "+juce::String(n.date)+(i==history.selected?" [selected]":"")+(n.mix?" [mix saved]":"")+(!n.equipmentPath.empty()?" [equipment linked]":"")+"\n";}
    report.setText(text.isEmpty()?"No recording generation history. Commit a reduction to begin.":text,false);if(selected>=0&&size_t(selected)<history.nodes.size())choice.setSelectedId(selected+1,juce::dontSendNotification);load();
   }
   void resized()override{auto r=getLocalBounds().reduced(14);auto header=r.removeFromTop(34);compareProduction.setBounds(header.removeFromRight(220).reduced(2));choice.setBounds(header.reduced(2));auto row=r.removeFromTop(38);recall.setBounds(row.removeFromLeft(250).reduced(2));confirm.setBounds(row.removeFromLeft(230));discard.setBounds(row.reduced(2));auto equipmentRow=r.removeFromBottom(38);captureEquipment.setBounds(equipmentRow.removeFromLeft(240).reduced(2));recallEquipment.setBounds(equipmentRow.removeFromLeft(240).reduced(2));detachEquipment.setBounds(equipmentRow.reduced(2));auto mixRow=r.removeFromBottom(38);withMix.setBounds(mixRow.removeFromLeft(210));saveMix.setBounds(mixRow.removeFromLeft(220).reduced(2));clearMix.setBounds(mixRow.reduced(2));auto editRow=r.removeFromBottom(36);save.setBounds(editRow.removeFromRight(220).reduced(2));name.setBounds(editRow.reduced(2));status.setBounds(r.removeFromBottom(34));notes.setBounds(r.removeFromBottom(115).reduced(2));report.setBounds(r.reduced(2));}
  };
  auto panel=std::make_unique<Panel>(generationHistory,valid,[safe,revision](int index,bool withMix){if(!safe||safe->clipRevision!=*revision||!safe->mixEditable())throw std::runtime_error("Project changed; reopen history");if(index<0){safe->generationHistory={};safe->generationSwitch.reset();safe->generationHistoryRevision=0;safe->generationClipRefs.clear();safe->appendSessionEvent("Discarded generation snapshots; audio retained");}else safe->recallHistoryNode(size_t(index),withMix);*revision=safe->clipRevision;},[safe,revision](int index,std::string name,std::string notes){if(!safe||safe->clipRevision!=*revision||!safe->mixEditable()||!safe->historyCurrent())throw std::runtime_error("Project changed; reopen history");orion::editGenerationMetadata(safe->generationHistory,size_t(index),name,notes);safe->appendSessionEvent("Updated generation notes: "+name);},[safe,revision](int index,bool capture)->std::optional<orion::MixState>{if(!safe||safe->clipRevision!=*revision||!safe->mixEditable()||safe->transport||safe->countIn.active||safe->reviewPlaying||!safe->historyCurrent())throw std::runtime_error("Stop playback and reopen current history");if(index<0||size_t(index)>=safe->generationHistory.nodes.size())throw std::runtime_error("Invalid generation selection");auto& n=safe->generationHistory.nodes[size_t(index)];if(capture){if(size_t(index)!=safe->generationHistory.selected)throw std::runtime_error("Recall the selected generation before capturing its mix");n.mix=orion::generationMixForPlayback(safe->currentMix(),n.state,safe->session.tracks.size());}else n.mix.reset();safe->appendSessionEvent(capture?"Captured generation mixer":"Removed generation mixer snapshot");return n.mix;},[safe,revision](int index,int op){if(!safe||safe->clipRevision!=*revision)throw std::runtime_error("Project changed; reopen history");auto path=safe->generationEquipmentAction(index,op);*revision=safe->clipRevision;return path;},[safe]{if(safe)safe->showProductionComparison();});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION branching generation history";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void openGenerationLibrary(const juce::File& parent){
  if(!mixEditable()||!parent.isDirectory())throw std::runtime_error("Open a session and choose an existing archive folder");
  std::vector<GenerationEntry> entries;int skipped=0;bool capped=false;
  auto add=[&](const juce::File& dir){try{entries.push_back(readGeneration(dir));}catch(...){++skipped;}};
  if(parent.getChildFile("Source provenance.orion-bounce").existsAsFile())add(parent);
  else{int seen=0;for(auto& entry:juce::RangedDirectoryIterator(parent,false,"ORION Bounce *",juce::File::findDirectories)){if(++seen>256){capped=true;break;}add(entry.getFile());}}
  std::sort(entries.begin(),entries.end(),[](const GenerationEntry& a,const GenerationEntry& b){return a.wave.getLastModificationTime()>b.wave.getLastModificationTime();});
  if(entries.empty()){setInfo("No valid reduction archives found. Select a bounce folder or its immediate parent.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=std::make_shared<uint64_t>(clipRevision);auto sheet=std::make_shared<orion::TapeSheet>(tapeSheet);std::vector<juce::String> targets;for(size_t i=0;i<session.tracks.size();i++)targets.push_back(juce::String(int(i+1))+" / "+(i<trackNames.size()?juce::String(trackNames[i]):juce::String("Channel")));
  struct Panel final:juce::Component{
   std::vector<GenerationEntry> entries;juce::ComboBox a,b;juce::Label notice,status;juce::TextEditor details;juce::TextButton playA{"Play A"},playB{"Play B"},takes{"Current project takes"},importA{"Import A inactive"},commitA{"Commit A reversibly"},original{"Restore original"},reduced{"Recall reduction"};juce::ToggleButton matched{"RMS match A/B"},allocate{"Assign destination tape"},reclaim{"Release matching source allocations"};juce::ComboBox target;
   std::function<void(const GenerationEntry&,const GenerationEntry&,int,bool)> play;std::function<void()> showTakes;std::function<void(const GenerationEntry&,int,bool,bool)> importAction;std::function<void(const GenerationEntry&,int,bool)> commitAction;std::function<void(bool)> recallAction;
   Panel(std::vector<GenerationEntry> e,int skipped,bool capped,std::function<void(const GenerationEntry&,const GenerationEntry&,int,bool)> fn,std::function<void()> tk,std::vector<juce::String> targets,std::function<void(const GenerationEntry&,int,bool,bool)> imp,std::function<void(const GenerationEntry&,int,bool)> commit,std::function<void(bool)> recallFn):entries(std::move(e)),play(std::move(fn)),showTakes(std::move(tk)),importAction(std::move(imp)),commitAction(std::move(commit)),recallAction(std::move(recallFn)){
    for(auto* c:std::array<juce::Component*,16>{&a,&b,&notice,&status,&details,&playA,&playB,&takes,&matched,&importA,&allocate,&reclaim,&target,&commitA,&original,&reduced})addAndMakeVisible(*c);
    notice.setText(juce::String(int(entries.size()))+" verified reductions | "+juce::String(skipped)+" unreadable or mismatched"+(capped?" | scan capped at 256 folders":""),juce::dontSendNotification);
    details.setMultiLine(true);details.setReadOnly(true);details.setScrollbarsShown(true);
    for(size_t i=0;i<entries.size();i++){auto& e=entries[i];auto name=e.folder.getFileName()+" / Tape "+juce::String(e.header.destination)+" / "+e.wave.getLastModificationTime().formatted("%Y-%m-%d %H:%M");a.addItem(name,int(i+1));b.addItem(name,int(i+1));}
    a.setSelectedId(1,juce::dontSendNotification);b.setSelectedId(entries.size()>1?2:1,juce::dontSendNotification);matched.setToggleState(entries.size()>1,juce::dontSendNotification);
    auto refresh=[this]{auto describe=[](const GenerationEntry& e){juce::String text=e.folder.getFullPathName()+"\n"+e.manifest+"\nEquipment sidecars:";for(int i=1;i<=4;i++){auto name="Insert "+juce::String(i);if(e.folder.getChildFile(name+".xml").existsAsFile()&&e.folder.getChildFile(name+".state").existsAsFile())text+="\n"+name+" descriptor and state present";}return text;};details.setText("A / "+describe(entries.at(size_t(a.getSelectedId()-1)))+"\n\nB / "+describe(entries.at(size_t(b.getSelectedId()-1))),false);};
    a.onChange=refresh;b.onChange=refresh;refresh();
    auto listen=[this](int v){try{play(entries.at(size_t(a.getSelectedId()-1)),entries.at(size_t(b.getSelectedId()-1)),v,matched.getToggleState());status.setText(v?"Playing B":"Playing A",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    playA.onClick=[listen]{listen(0);};playB.onClick=[listen]{listen(1);};takes.onClick=[this]{showTakes();};
    for(size_t i=0;i<targets.size();i++)target.addItem(targets[i],int(i+1));target.setTextWhenNothingSelected("Choose destination session channel");reclaim.setEnabled(false);allocate.onClick=[this]{reclaim.setEnabled(allocate.getToggleState());if(!allocate.getToggleState())reclaim.setToggleState(false,juce::dontSendNotification);};
    importA.onClick=[this]{try{if(target.getSelectedId()<1)throw std::runtime_error("Choose destination channel explicitly");importAction(entries.at(size_t(a.getSelectedId()-1)),target.getSelectedId()-1,allocate.getToggleState(),reclaim.getToggleState());status.setText("Imported inactive; original audio unchanged. Use Takes / comp to activate.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    commitA.onClick=[this]{try{if(target.getSelectedId()<1||!allocate.getToggleState())throw std::runtime_error("Choose an empty destination channel and enable destination tape assignment");commitAction(entries.at(size_t(a.getSelectedId()-1)),target.getSelectedId()-1,reclaim.getToggleState());status.setText("Reduced playback committed; restore original at any time before changing take or tape state.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    auto recall=[this](bool on){try{recallAction(on);status.setText(on?"Reduced playback selected.":"Original playback restored.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};original.onClick=[recall]{recall(false);};reduced.onClick=[recall]{recall(true);};
    setSize(1050,728);
   }
   void resized()override{auto r=getLocalBounds().reduced(14);notice.setBounds(r.removeFromTop(30));a.setBounds(r.removeFromTop(34).reduced(2));b.setBounds(r.removeFromTop(34).reduced(2));auto row=r.removeFromTop(38);playA.setBounds(row.removeFromLeft(125).reduced(2));playB.setBounds(row.removeFromLeft(125).reduced(2));matched.setBounds(row.removeFromLeft(180));takes.setBounds(row.removeFromLeft(220).reduced(2));auto imp=r.removeFromTop(38);target.setBounds(imp.removeFromLeft(270).reduced(2));allocate.setBounds(imp.removeFromLeft(190));reclaim.setBounds(imp.removeFromLeft(275));importA.setBounds(imp.reduced(2));auto switchRow=r.removeFromTop(38);commitA.setBounds(switchRow.removeFromLeft(220).reduced(2));original.setBounds(switchRow.removeFromLeft(210).reduced(2));reduced.setBounds(switchRow.removeFromLeft(210).reduced(2));status.setBounds(r.removeFromBottom(32));details.setBounds(r.reduced(2));}
  };
  auto panel=std::make_unique<Panel>(std::move(entries),skipped,capped,[safe](const GenerationEntry& a,const GenerationEntry& b,int version,bool matched){
   if(!safe||!safe->mixEditable())throw std::runtime_error("Session unavailable");
   auto chosen=safe->generationReviewPlan(version?b:a);float gain=1.f;
   if(matched){auto pa=safe->generationReviewPlan(a),pb=safe->generationReviewPlan(b);if(pa.frames!=pb.frames||pa.rate!=pb.rate)throw std::runtime_error("Matched comparison requires equal duration and sample rate; uncheck RMS match for independent audition");
    auto measure=[safe](const ReviewPlan& p){auto r=safe->openReviewSource(p,p.paths.front());juce::AudioBuffer<float> block(2,8192);orion::ReductionRms rms;for(uint64_t pos=0;pos<p.frames;){int n=int(std::min<uint64_t>(8192,p.frames-pos));if(!r->read(&block,0,n,juce::int64(pos),true,true))throw std::runtime_error("Archive read failed");rms.add(block.getReadPointer(0),block.getReadPointer(1),n);pos+=uint64_t(n);}return rms.rms();};auto gains=orion::reductionMatch(measure(pa),measure(pb));gain=gains[size_t(version)];}
   safe->startBatchReview(chosen,gain);safe->setInfo(juce::String("Archived reduction ")+(version?"B":"A")+(matched?" / RMS comparison":" / original level"));
  },[safe]{if(safe)safe->showTakes();},targets,[safe,revision,sheet](const GenerationEntry& e,int track,bool allocate,bool reclaim){if(!safe||safe->clipRevision!=*revision||!orion::sameTapeSheet(safe->tapeSheet,*sheet))throw std::runtime_error("Session or track sheet changed; reopen generation library");safe->importGeneration(e,track,allocate,reclaim);*revision=safe->clipRevision;*sheet=safe->tapeSheet;},[safe,revision,sheet](const GenerationEntry& e,int track,bool reclaim){if(!safe||safe->clipRevision!=*revision||!orion::sameTapeSheet(safe->tapeSheet,*sheet))throw std::runtime_error("Session or track sheet changed; reopen library");safe->commitGeneration(e,track,reclaim);*revision=safe->clipRevision;*sheet=safe->tapeSheet;},[safe,revision,sheet](bool reduced){if(!safe)throw std::runtime_error("Session closed");safe->recallGeneration(reduced);*revision=safe->clipRevision;*sheet=safe->tapeSheet;});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION recording-generation library";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showGenerationLibrary(){
  if(!mixEditable()){setInfo("Open a session and finish recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);chooser=std::make_unique<juce::FileChooser>("Choose reduction archive folder or immediate parent",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{safe->openGenerationLibrary(f.getResult());}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
 }
 void showTapeBounce(){
  if(!mixEditable()){setInfo("Open a session and finish recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto baseline=tapeSheet;auto counts=orion::tapeOccupancy(baseline,session.tracks.size());
  if(!baseline.capacity){setInfo("Save a tape track sheet before planning a reduction.");return;}
  std::vector<juce::String> names;for(size_t i=0;i<session.tracks.size();i++)names.push_back(juce::String(int(i+1))+" / "+(i<trackNames.size()?juce::String(trackNames[i]):juce::String("Channel")));
  struct Panel final:juce::Component{
   juce::Label notice,status,head,masterLabel,outputLabel;juce::ComboBox destination,recordingChain;juce::ToggleButton mono{"Dual mono"},audition{"Audition saved WAV"};juce::TextButton render{"Render to archive"},measure{"Measure peak"},prepare{"Prepare A/B"},playA{"Play A / clean"},playB{"Play B / processed"};juce::ToggleButton matched{"RMS match"};std::shared_ptr<ReductionPreview> preview;
   juce::Slider master,output;std::array<juce::Slider,4> wet;std::array<juce::Label,4> wetLabels;std::array<juce::ToggleButton,24> sources;std::array<juce::Slider,16> levels,pans;std::array<juce::ToggleButton,16> mutes,inverts;std::array<juce::Label,16> labels;
   orion::TapeSheet sheet;std::vector<juce::String> names;
   std::function<void(std::vector<int>,int,bool,bool,orion::BounceMix)> action;std::function<float(std::vector<int>,int,bool,orion::BounceMix)> meter;std::function<std::shared_ptr<ReductionPreview>(std::vector<int>,int,bool,orion::BounceMix)> prep;std::function<void(const std::shared_ptr<ReductionPreview>&,int,bool)> playPreview;
   Panel(orion::TapeSheet s,std::array<int,25> counts,std::vector<juce::String> n,std::function<void(std::vector<int>,int,bool,bool,orion::BounceMix)> fn,std::function<float(std::vector<int>,int,bool,orion::BounceMix)> m,std::function<std::shared_ptr<ReductionPreview>(std::vector<int>,int,bool,orion::BounceMix)> pr,std::function<void(const std::shared_ptr<ReductionPreview>&,int,bool)> pl):sheet(s),names(std::move(n)),action(std::move(fn)),meter(std::move(m)),prep(std::move(pr)),playPreview(std::move(pl)){
    for(auto* x:std::array<juce::Component*,17>{&notice,&status,&destination,&mono,&audition,&render,&measure,&master,&head,&masterLabel,&recordingChain,&output,&outputLabel,&prepare,&playA,&playB,&matched})addAndMakeVisible(*x);
    notice.setText("Active full-length WAVs only. Fixed 1/N source scale; no automatic normalization. Pan is stereo balance only.",juce::dontSendNotification);
    head.setText("Channel / tape position               Source trim (dB)                Balance L/R                 Mute     Polarity",juce::dontSendNotification);
    masterLabel.setText("Master trim (dB)",juce::dontSendNotification);master.setRange(-48,0,.1);master.setValue(0);master.setTextBoxStyle(juce::Slider::TextBoxRight,false,64,22);
    audition.setToggleState(true,juce::dontSendNotification);
    auto changed=[this]{preview.reset();playA.setEnabled(false);playB.setEnabled(false);status.setText("Settings changed; measure or prepare A/B again.",juce::dontSendNotification);};
    recordingChain.addItem("No reduction inserts (clean)",1);for(size_t i=0;i<names.size();i++)recordingChain.addItem("Copy recording inserts: "+names[i],int(i+2));recordingChain.setSelectedId(1,juce::dontSendNotification);recordingChain.onChange=changed;recordingChain.setTooltip("Independent stereo VST3 copies; bounded constant latency, no automation or sidechains; fixed output duration.");
    outputLabel.setText("Output trim (dB)",juce::dontSendNotification);output.setRange(-48,0,.1);output.setValue(0);output.setTextBoxStyle(juce::Slider::TextBoxRight,false,60,22);output.onValueChange=changed;
    for(size_t i=0;i<wet.size();i++){addAndMakeVisible(wet[i]);addAndMakeVisible(wetLabels[i]);wetLabels[i].setText("Insert "+juce::String(int(i+1))+" wet scale %",juce::dontSendNotification);wet[i].setRange(0,100,1);wet[i].setValue(100);wet[i].setTextBoxStyle(juce::Slider::TextBoxRight,false,48,22);wet[i].onValueChange=changed;}
    for(int i=1;i<=sheet.capacity;i++){auto& b=sources[size_t(i-1)];addAndMakeVisible(b);b.setButtonText("Tape "+juce::String(i)+" ("+juce::String(counts[i])+")");b.setEnabled(counts[i]>0);b.onClick=changed;if(!counts[i])destination.addItem("Free tape "+juce::String(i),i);}
    for(size_t i=0;i<names.size();i++){for(auto* c:std::array<juce::Component*,5>{&labels[i],&levels[i],&pans[i],&mutes[i],&inverts[i]})addAndMakeVisible(*c);labels[i].setText(names[i]+" / T"+juce::String(sheet.allocation[i]),juce::dontSendNotification);
     levels[i].setRange(-48,12,.1);levels[i].setValue(0);levels[i].setTextBoxStyle(juce::Slider::TextBoxRight,false,55,22);pans[i].setRange(-1,1,.01);pans[i].setValue(0);pans[i].setTextBoxStyle(juce::Slider::TextBoxRight,false,48,22);mutes[i].setButtonText("M");inverts[i].setButtonText("Invert");
     levels[i].onValueChange=pans[i].onValueChange=changed;mutes[i].onClick=inverts[i].onClick=changed;}
    master.onValueChange=changed;destination.onChange=changed;mono.onClick=[this,changed]{for(size_t i=0;i<names.size();i++)pans[i].setEnabled(!mono.getToggleState());changed();};
    if(destination.getNumItems())destination.setSelectedItemIndex(0);else{render.setEnabled(false);measure.setEnabled(false);prepare.setEnabled(false);}
    measure.onClick=[this]{try{auto peak=meter(selection(),destination.getSelectedId(),mono.getToggleState(),settings());auto db=peak>0?juce::String(20*std::log10(peak),2)+" dBFS":juce::String("silence");status.setText("Sample peak: "+db+(peak>1?" | CLIPS: reduce trim":" | Within full scale"),juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    render.onClick=[this]{try{action(selection(),destination.getSelectedId(),mono.getToggleState(),audition.getToggleState(),settings());status.setText("Choose archive parent folder. No source changes.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    matched.setToggleState(true,juce::dontSendNotification);playA.setEnabled(false);playB.setEnabled(false);
    prepare.onClick=[this]{try{preview.reset();playA.setEnabled(false);playB.setEnabled(false);preview=prep(selection(),destination.getSelectedId(),mono.getToggleState(),settings());playA.setEnabled(true);playB.setEnabled(true);auto db=[](double r){return r>1e-8?juce::String(20*std::log10(r),2)+" dBFS":juce::String("silence");};status.setText("A RMS "+db(preview->rms[0])+" / B RMS "+db(preview->rms[1])+((preview->rms[0]<1e-8||preview->rms[1]<1e-8)?" | silent version: matching disabled":" | ready for comparison"),juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    auto listen=[this](int version){try{playPreview(preview,version,matched.getToggleState());}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};playA.onClick=[listen]{listen(0);};playB.onClick=[listen]{listen(1);};
    setSize(1060,358+int((sheet.capacity+5)/6)*26+int(names.size())*30);
   }
   std::vector<int> selection()const{std::vector<int> out;for(int i=1;i<=sheet.capacity;i++)if(sources[size_t(i-1)].getToggleState())out.push_back(i);return out;}
   orion::BounceMix settings()const{orion::BounceMix mix;mix.masterDb=float(master.getValue());mix.recordingChain=recordingChain.getSelectedId()-2;mix.outputDb=float(output.getValue());for(size_t i=0;i<wet.size();i++)mix.insertMix[i]=float(wet[i].getValue()/100.);for(size_t i=0;i<names.size();i++)mix.strips[i]={float(levels[i].getValue()),float(pans[i].getValue()),mutes[i].getToggleState(),inverts[i].getToggleState()};return mix;}
   void resized()override{auto r=getLocalBounds().reduced(12);notice.setBounds(r.removeFromTop(30));auto row=r.removeFromTop(34);destination.setBounds(row.removeFromLeft(160).reduced(2));mono.setBounds(row.removeFromLeft(115));audition.setBounds(row.removeFromLeft(180));masterLabel.setBounds(row.removeFromLeft(130));master.setBounds(row.reduced(2));auto rackRow=r.removeFromTop(34);recordingChain.setBounds(rackRow.removeFromLeft(570).reduced(2));outputLabel.setBounds(rackRow.removeFromLeft(135));output.setBounds(rackRow.reduced(2));auto labelsRow=r.removeFromTop(26);auto knobs=r.removeFromTop(36);for(size_t i=0;i<wet.size();i++){int remaining=int(wet.size()-i);wetLabels[i].setBounds(labelsRow.removeFromLeft(labelsRow.getWidth()/remaining).reduced(2));wet[i].setBounds(knobs.removeFromLeft(knobs.getWidth()/remaining).reduced(2));}
    int w=r.getWidth()/6,top=r.getY();for(int i=0;i<sheet.capacity;i++)sources[size_t(i)].setBounds(r.getX()+(i%6)*w,top+(i/6)*26,w,26);r.removeFromTop(((sheet.capacity+5)/6)*26);head.setBounds(r.removeFromTop(26));
    for(size_t i=0;i<names.size();i++){auto line=r.removeFromTop(30);labels[i].setBounds(line.removeFromLeft(280));levels[i].setBounds(line.removeFromLeft(250));pans[i].setBounds(line.removeFromLeft(200));mutes[i].setBounds(line.removeFromLeft(65));inverts[i].setBounds(line);}
    status.setBounds(r.removeFromTop(32));auto buttons=r.removeFromTop(36);measure.setBounds(buttons.removeFromLeft(160).reduced(2));render.setBounds(buttons.removeFromLeft(220).reduced(2));auto ab=r.removeFromTop(36);prepare.setBounds(ab.removeFromLeft(160).reduced(2));playA.setBounds(ab.removeFromLeft(170).reduced(2));playB.setBounds(ab.removeFromLeft(180).reduced(2));matched.setBounds(ab.removeFromLeft(150).reduced(2));}
  };
  auto valid=[safe,rev,baseline]{if(!safe||safe->clipRevision!=rev||!orion::sameTapeSheet(baseline,safe->tapeSheet))throw std::runtime_error("Session or tape sheet changed; reopen reduction panel");};
  auto panel=std::make_unique<Panel>(baseline,counts,names,[safe,valid](std::vector<int> positions,int dest,bool mono,bool audition,orion::BounceMix mix){
   valid();if(!safe->mixEditable()||safe->transport||safe->countIn.active||safe->reviewPlaying)throw std::runtime_error("Stop transport before bouncing");
   auto rate=safe->sampleRate;auto frames=uint64_t(std::floor(safe->session.bars*16*15./safe->session.bpm*rate));orion::bounceTakeIndices(safe->tapeSheet,safe->session.tracks.size(),positions,dest,safe->audioClips,rate,frames);orion::validateBounceMix(mix);safe->captureReductionChain(mix.recordingChain);
   safe->chooser=std::make_unique<juce::FileChooser>("Choose bounce archive parent",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"");
   safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe,valid,positions,dest,mono,audition,mix](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{valid();safe->renderTapeBounce(positions,dest,mono,f.getResult(),audition,mix);}catch(const std::exception& e){safe->setInfo("Bounce failed; original sources unchanged. "+juce::String(e.what()));}});
  },[safe,valid](std::vector<int> positions,int dest,bool mono,orion::BounceMix mix){valid();return safe->processTapeReduction(positions,dest,mono,mix);},[safe,valid](std::vector<int> positions,int dest,bool mono,orion::BounceMix mix){valid();return safe->prepareReductionPreview(positions,dest,mono,mix);},[safe,valid](const std::shared_ptr<ReductionPreview>& p,int version,bool matched){valid();safe->playReductionPreview(p,version,matched);});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION reduction mixing console";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showBatchReview(){
  if(!mixEditable()){setInfo("Finish recording or plugin loading first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;int track=chosenTrack;
  struct Panel final:juce::Component{
   juce::ComboBox a,b;juce::Slider first,last;juce::ToggleButton dry{"Dry archives"},match{"Match RMS (scan both passages before playback)"};juce::TextButton playA{"Hear A"},playB{"Hear B"},stop{"Stop review"};juce::Label intro,firstLabel,lastLabel,status;
   std::function<juce::String(int,size_t,size_t,int,int,bool,bool)> action;
   Panel(const std::vector<orion::ClipSpec>& clips,int track,int steps,std::function<juce::String(int,size_t,size_t,int,int,bool,bool)> fn):action(std::move(fn)){
    for(auto* c:std::array<juce::Component*,13>{&a,&b,&first,&last,&dry,&match,&playA,&playB,&stop,&intro,&firstLabel,&lastLabel,&status})addAndMakeVisible(*c);
    intro.setText("Compare matching take groups at equal channel weights. No live instruments or mix processing.",juce::dontSendNotification);
    int initial=0,other=0;for(size_t i=0;i<clips.size();i++)if(clips[i].take&&clips[i].track==track){int id=int(i+1);auto name=juce::String(id)+" | "+juce::File(juce::String(clips[i].path)).getFileName()+" | "+juce::String(clips[i].date);a.addItem(name,id);b.addItem(name,id);if(!initial)initial=id;else other=id;}
    if(initial){a.setSelectedId(initial);b.setSelectedId(other?other:initial);}
    for(auto* v:{&first,&last}){v->setSliderStyle(juce::Slider::LinearHorizontal);v->setTextBoxStyle(juce::Slider::TextBoxRight,false,90,24);}first.setRange(0,steps-1,1);last.setRange(1,steps,1);last.setValue(steps);
    firstLabel.setText("Start step (0-based)",juce::dontSendNotification);lastLabel.setText("End step (exclusive)",juce::dontSendNotification);
    playA.onClick=[this]{run(1);};playB.onClick=[this]{run(2);};stop.onClick=[this]{run(0);};setSize(870,320);
   }
   void run(int op){try{if(op&&(a.getSelectedId()<1||b.getSelectedId()<1))throw std::runtime_error("Select two takes");status.setText(action(op,size_t(std::max(0,a.getSelectedId()-1)),size_t(std::max(0,b.getSelectedId()-1)),int(first.getValue()),int(last.getValue()),dry.getToggleState(),match.getToggleState()),juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void resized()override{auto r=getLocalBounds().reduced(12);intro.setBounds(r.removeFromTop(36));a.setBounds(r.removeFromTop(34));b.setBounds(r.removeFromTop(34));auto row=r.removeFromTop(36);firstLabel.setBounds(row.removeFromLeft(180));first.setBounds(row);row=r.removeFromTop(36);lastLabel.setBounds(row.removeFromLeft(180));last.setBounds(row);row=r.removeFromTop(32);dry.setBounds(row.removeFromLeft(175));match.setBounds(row);row=r.removeFromTop(40);int count=3;for(auto* v:{&playA,&playB,&stop})v->setBounds(row.removeFromLeft(row.getWidth()/count--).reduced(2));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>(clipSpecs(),track,session.bars*16,[safe,rev](int op,size_t a,size_t b,int first,int last,bool dry,bool match)->juce::String{
   if(!safe||safe->clipRevision!=rev||!safe->mixEditable())throw std::runtime_error("Session changed; reopen comparison");
   if(!op){const juce::ScopedLock l(safe->lock);if(safe->reviewPlaying)safe->resetLocked();return "Review stopped.";}
   ReviewPlan pa,pb;{const juce::ScopedLock l(safe->lock);safe->resetLocked();pa=safe->planBatchReview(a,first,last,dry);pb=safe->planBatchReview(b,first,last,dry);}
   if(!orion::sameTakeTracks(pa.members,pb.members))throw std::runtime_error("A and B must have identical channel membership");
   float gain=1;juce::String msg="Equal-weight direct monitor sum";
   if(match){auto la=safe->measureReview(pa),lb=safe->measureReview(pb);auto g=orion::matchReview(la,lb);gain=op==1?g.a:g.b;msg<<" | A "<<juce::String(orion::levelDb(g.a),1)<<" dB; B "<<juce::String(orion::levelDb(g.b),1)<<" dB";}
   safe->startBatchReview(op==1?pa:pb,gain);return msg;
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION synchronized take comparison";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showGraphicalComp(){
  if(!mixEditable()){setInfo("Stop recording or plugin loading first.");return;}
  {const juce::ScopedLock l(lock);resetLocked();}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto pr=pluginRevision;
  auto valid=[safe,rev,pr]{return safe&&safe->mixEditable()&&!safe->saveHold()&&safe->clipRevision==rev&&safe->pluginRevision==pr;};
  auto panel=std::make_unique<TakeCompPanel>(clipSpecs(),chosenTrack,session.bars*16,session.bpm,[safe,valid](size_t base,std::vector<orion::CompPassage> recipe,bool dry){
   if(!valid())throw std::runtime_error("Session changed; reopen comp editor");auto& c=safe->audioClips.at(base);orion::validateCompRecipe(recipe,safe->clipSpecs(),base,safe->session.bars*16,safe->session.bpm,c.diskRate,c.diskFrames);
   safe->chooser=std::make_unique<juce::FileChooser>("Choose folder for new comp take(s)",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"");
   safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe,valid,base,recipe,dry](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{if(!valid())throw std::runtime_error("Session changed; reopen comp editor");safe->renderCompRecipe(base,recipe,f.getResult(),dry);}catch(const std::exception& e){safe->setInfo("Comp not added; original takes unchanged. Any output files remain in the comp folder. "+juce::String(e.what()));}});
  },valid,[safe,valid](int mode,size_t a,size_t b,int first,int last,bool dry,bool batch,bool match)->juce::String{
   if(!valid())throw std::runtime_error("Session changed");
   if(mode==0){const juce::ScopedLock l(safe->lock);if(safe->reviewPlaying)safe->resetLocked();return "Review stopped.";}
   if(!batch&&!match){safe->startTakeReview(mode==1?a:b,first,last,dry);return "Direct selected-channel WAV review; recipe unchanged.";}
   auto plan=[&](size_t i){return safe->planBatchReview(i,first,last,dry,batch);};
   auto chosen=plan(mode==1?a:b);float gain=1;juce::String message=batch?"Linked-channel direct monitor average":"Selected-channel direct WAV review";
   if(match){auto pa=plan(a),pb=plan(b);if(!orion::sameTakeTracks(pa.members,pb.members))throw std::runtime_error("Review sources require identical channels");auto levels=orion::matchReview(safe->measureReview(pa),safe->measureReview(pb));gain=mode==1?levels.a:levels.b;message<<" | A "<<juce::String(orion::levelDb(levels.a),1)<<" dB / B "<<juce::String(orion::levelDb(levels.b),1)<<" dB";}
   safe->startBatchReview(chosen,gain);return message;
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION graphical take comping";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showTakes(){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Stop recording or plugin loading first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=std::make_shared<uint64_t>(clipRevision);int track=chosenTrack;
  struct Panel final:juce::Component{
   juce::ComboBox take,donor,rating;juce::TextEditor comment,start,end,fade;juce::Label detail,status;juce::TextButton activate{"Activate take / batch"},save{"Save notes"},comp{"Create comp WAV"};
   std::vector<orion::ClipSpec> specs;int track;
   std::function<std::vector<orion::ClipSpec>(int,int,std::string,bool)> edit;std::function<void(int,int,double,double,double)> render;
   Panel(std::vector<orion::ClipSpec> s,int t,std::function<std::vector<orion::ClipSpec>(int,int,std::string,bool)> e,std::function<void(int,int,double,double,double)> r):specs(std::move(s)),track(t),edit(std::move(e)),render(std::move(r)){
    for(auto* c:std::array<juce::Component*,12>{&take,&donor,&rating,&comment,&start,&end,&fade,&detail,&status,&activate,&save,&comp})addAndMakeVisible(*c);
    for(int i=0;i<=5;i++)rating.addItem(juce::String(i)+" / 5",i+1);comment.setTextToShowWhenEmpty("Take notes",juce::Colours::grey);start.setText("0");end.setText("1");fade.setText("0.02");
    take.onChange=[this]{load();};activate.onClick=[this]{update(true);};save.onClick=[this]{update(false);};
    comp.onClick=[this]{try{int a=take.getSelectedId()-1,b=donor.getSelectedId()-1;if(a<0||b<0)throw std::runtime_error("Choose two takes.");render(a,b,number(start),number(end),number(fade));status.setText("Choose a new WAV filename; reopen this panel after creation.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    refresh(-1);setSize(760,350);
   }
   static double number(const juce::TextEditor& e){std::istringstream in(e.getText().toStdString());in.imbue(std::locale::classic());double v;std::string extra;if(!(in>>v)||(in>>extra)||!std::isfinite(v))throw std::runtime_error("Enter finite times in seconds.");return v;}
   void refresh(int selected){take.clear(juce::dontSendNotification);donor.clear(juce::dontSendNotification);int first=0;for(int i=0;i<int(specs.size());i++)if(specs[i].take&&specs[i].track==track){auto& a=specs[i];auto name=juce::String(a.active?"ACTIVE | ":"ARCHIVE | ")+juce::File(juce::String(a.path)).getFileName()+(a.batch.empty()?"":" [batch]");take.addItem(name,i+1);donor.addItem(name,i+1);if(!first||a.active)first=i+1;}take.setSelectedId(selected>=0?selected+1:first,juce::dontSendNotification);load();}
   void load(){int i=take.getSelectedId()-1;if(i<0){detail.setText("No takes on this track.",juce::dontSendNotification);return;}auto& a=specs[i];rating.setSelectedId(a.rating+1,juce::dontSendNotification);comment.setText(juce::String(a.comment));detail.setText(juce::String(a.date)+" | "+juce::String(a.length,2)+" s"+(a.batch.empty()?" | isolated":" | synchronized batch"),juce::dontSendNotification);}
   void update(bool active){try{int i=take.getSelectedId()-1;if(i<0)throw std::runtime_error("Choose a take.");specs=edit(i,rating.getSelectedId()-1,comment.getText().toStdString(),active);refresh(i);status.setText(active?"Take selection committed.":"Notes saved.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff181e1c));g.setColour(juce::Colours::lightgrey);g.drawText("Base / selected take",12,12,175,30,juce::Justification::centredLeft);g.drawText("Donor take",12,174,175,30,juce::Justification::centredLeft);g.drawText("Start / end / fade (s)",12,214,175,30,juce::Justification::centredLeft);}
   void resized()override{take.setBounds(190,12,550,30);detail.setBounds(12,48,728,30);rating.setBounds(12,85,110,30);comment.setBounds(132,85,608,30);activate.setBounds(12,125,220,30);save.setBounds(242,125,150,30);donor.setBounds(190,174,550,30);start.setBounds(190,214,130,30);end.setBounds(330,214,130,30);fade.setBounds(470,214,130,30);comp.setBounds(12,260,220,30);status.setBounds(12,302,728,32);}
  };
  auto panel=std::make_unique<Panel>(clipSpecs(),track,[safe,rev](int i,int rating,std::string notes,bool active){
   if(!safe||safe->clipRevision!=*rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen Takes / comp.");
   if(i<0||i>=int(safe->audioClips.size())||rating<0||rating>5||notes.size()>1024)throw std::runtime_error("Invalid take or notes (1024 bytes maximum).");
   const juce::ScopedLock l(safe->lock);if(active)safe->activateArchived(size_t(i));safe->audioClips[i].spec.rating=rating;safe->audioClips[i].spec.comment=std::move(notes);*rev=++safe->clipRevision;return safe->clipSpecs();
  },[safe,rev](int a,int b,double start,double end,double fade){
   if(!safe||safe->clipRevision!=*rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen Takes / comp.");
   auto version=*rev;safe->chooser=std::make_unique<juce::FileChooser>("Choose new comp WAV",juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("ORION comp.wav"),"*.wav");
   safe->chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,version,a,b,start,end,fade](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{if(safe->clipRevision!=version||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen Takes / comp.");const juce::ScopedLock l(safe->lock);safe->createComp(size_t(a),size_t(b),start,end,fade,f.getResult().withFileExtension("wav"));}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION take archive / passage comping";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void chooseReamp(){
  if(!loaded||printing||captureActive.load()||loadingPlugin||channels[chosenTrack].committed){setInfo("Select an isolated SOURCE track first (Source / take).");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;int track=chosenTrack;
  chooser=std::make_unique<juce::FileChooser>("Choose archived dry WAV",juce::File(),"*.wav");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,rev,track](const juce::FileChooser& f){
   if(!safe||!f.getResult().existsAsFile())return;auto file=f.getResult();
   juce::MessageManager::callAsync([safe,rev,track,file]{
    if(!safe)return;
    try{
     if(!safe->loaded||safe->clipRevision!=rev||safe->printing||safe->loadingPlugin||safe->captureActive.load()||safe->channels[track].committed)throw std::runtime_error("Session changed; reopen reamp.");
     orion::validateReampRoute(track,int(safe->session.tracks.size()),safe->instrumentRoutes());
     auto data=safe->readWave(file,orion::clipMemoryLimit-safe->clipBytes(safe->audioClips));
     safe->chooser=std::make_unique<juce::FileChooser>("Choose NEW reamp output WAV",file.getSiblingFile("ORION reamp.wav"),"*.wav");
     safe->chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,rev,track,data,file](const juce::FileChooser& out){
      if(!safe||out.getResult()==juce::File())return;
      try{if(safe->clipRevision!=rev)throw std::runtime_error("Session changed; reopen reamp.");orion::PrintSelection sel;sel.tracks[track]=true;safe->beginPrintSelection(sel,out.getResult().withFileExtension("wav"),false,data,track,file.getFileName().toStdString().substr(0,1000));}
      catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}
     });
    }catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}
   });
  });
 }
 uint64_t checkRecordingDesk(orion::PrintSelection selection,bool dryReamp=false){
  if(!mixEditable())throw std::runtime_error("Finish recording or plugin loading first");
  if(rehearsal||passage.active)throw std::runtime_error("Stop rehearsal or passage audition first");
  if(deferredCount())throw std::runtime_error("Resolve deferred plugins");
  bool unavailable=false;eachSlot([&](Slot& slot,bool){unavailable|=bool(slot.instance)&&!slot.ready;});
  if(unavailable)throw std::runtime_error("Plugin unavailable; inspect inventory");
  if(auditionAltersSignal())throw std::runtime_error("Clear effect audition trim or bypass");
  if(!deviceManager.getCurrentAudioDevice()||!audioReady())throw std::runtime_error("No ready audio device; inspect Diagnostics");
  requireInternalPrint(dryReamp);
  double seconds=session.bars*16*15./session.bpm;if(seconds>600)throw std::runtime_error("Print length exceeds ten minutes");
  std::array<bool,16> committed{};for(int i=0;i<16;i++)committed[i]=channels[i].committed;
  orion::validatePrintBatch(selection,clipSpecs());
  return orion::validateStreamPrint(selection,committed,instrumentRoutes(),int(session.tracks.size()),uint64_t(std::floor(seconds*sampleRate)),audioClips.size());
 }
 void showPunch(){
  if(!mixEditable()){setInfo("Stop recording or plugin loading first.");return;}
  int track=chosenTrack;if(channels[track].committed){setInfo("Return selected track to source first; original takes remain archived.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision,pluginsRev=pluginRevision;
  struct Panel final:juce::Component{
   juce::ComboBox base;juce::Slider first,last,fade;juce::Label intro,firstLabel,lastLabel,fadeLabel,status;juce::ToggleButton dry{"Archive full donor dry WAV"},count{"Use count-in"};juce::TextButton start{"Record donor / assemble punch"};
   std::function<void(size_t,orion::PunchRange,bool,bool)> run;
   Panel(const std::vector<orion::ClipSpec>& clips,int track,int steps,std::function<void(size_t,orion::PunchRange,bool,bool)> fn):run(std::move(fn)){
    for(auto* c:std::array<juce::Component*,12>{&base,&first,&last,&fade,&intro,&firstLabel,&lastLabel,&fadeLabel,&status,&dry,&count,&start})addAndMakeVisible(*c);
    intro.setText("Record a full aligned donor; only the chosen passage is copied into a new inactive take.",juce::dontSendNotification);
    int initial=0;for(size_t i=0;i<clips.size();i++)if(clips[i].track==track&&clips[i].take&&clips[i].batch.empty()){base.addItem(juce::File(juce::String(clips[i].path)).getFileName(),int(i+1));if(!initial||clips[i].active)initial=int(i+1);}base.setSelectedId(initial);
    for(auto* v:{&first,&last,&fade}){v->setSliderStyle(juce::Slider::LinearHorizontal);v->setTextBoxStyle(juce::Slider::TextBoxRight,false,80,24);}
    first.setRange(0,steps-1,1);last.setRange(1,steps,1);last.setValue(std::min(16,steps));fade.setRange(0,.5,.001);fade.setValue(.02);fade.setTextValueSuffix(" s");
    firstLabel.setText("Punch in (0-based step)",juce::dontSendNotification);lastLabel.setText("Punch out (exclusive step)",juce::dontSendNotification);fadeLabel.setText("Boundary crossfade",juce::dontSendNotification);count.setToggleState(true,juce::dontSendNotification);
    start.setEnabled(initial>0);start.onClick=[this]{try{if(base.getSelectedId()<1)throw std::runtime_error("Select a base take");run(size_t(base.getSelectedId()-1),{int(first.getValue()),int(last.getValue()),fade.getValue()},dry.getToggleState(),count.getToggleState());status.setText("Choose take folder. Both donor and composite will be archived for review.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};setSize(790,310);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);intro.setBounds(r.removeFromTop(34));base.setBounds(r.removeFromTop(34));juce::Label* labels[]={&firstLabel,&lastLabel,&fadeLabel};juce::Slider* sliders[]={&first,&last,&fade};for(int i=0;i<3;i++){auto row=r.removeFromTop(36);labels[i]->setBounds(row.removeFromLeft(200));sliders[i]->setBounds(row);}auto row=r.removeFromTop(34);dry.setBounds(row.removeFromLeft(350));count.setBounds(row);start.setBounds(r.removeFromTop(36).removeFromLeft(300));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>(clipSpecs(),track,session.bars*16,[safe,rev,pluginsRev,track](size_t base,orion::PunchRange range,bool dry,bool count){
   if(!safe||!safe->mixEditable()||safe->clipRevision!=rev||safe->pluginRevision!=pluginsRev)throw std::runtime_error("Session changed; reopen punch");
   orion::PrintSelection sel;sel.tracks[track]=true;sel.dry=dry;{const juce::ScopedLock l(safe->lock);safe->checkRecordingDesk(sel);orion::validateReampRoute(track,int(safe->session.tracks.size()),safe->instrumentRoutes());orion::punchFrames(range,safe->session.bars*16,safe->session.bpm,safe->sampleRate,uint64_t(std::floor(safe->session.bars*16*15./safe->session.bpm*safe->sampleRate)));}
   safe->chooser=std::make_unique<juce::FileChooser>("Choose folder for punch donor and composite",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"");
   safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe,rev,pluginsRev,sel,base,range,count](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{if(!safe->mixEditable()||safe->clipRevision!=rev||safe->pluginRevision!=pluginsRev)throw std::runtime_error("Session changed; reopen punch");safe->beginPrintSelection(sel,f.getResult(),true,{},-1,{},true,count,PunchRequest{base,range});}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION punch passage (isolated track)";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showBatchReamp(){
  if(!mixEditable()){setInfo("Stop recording or plugin loading first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision,pr=pluginRevision;int track=chosenTrack;
  struct Panel final:juce::Component{
   juce::ComboBox take;juce::Label header,details,status;juce::TextButton start{"Choose folder / reamp batch"};
   std::function<juce::String(size_t)> check;std::function<void(size_t)> run;
   Panel(const std::vector<orion::ClipSpec>& clips,int track,std::function<juce::String(size_t)> validate,std::function<void(size_t)> fn):check(std::move(validate)),run(std::move(fn)){
    for(auto* c:std::array<juce::Component*,5>{&take,&header,&details,&status,&start})addAndMakeVisible(*c);
    header.setText("Reprocess complete dry archives through the current recording equipment.",juce::dontSendNotification);
    for(size_t i=0;i<clips.size();i++)if(clips[i].track==track&&clips[i].take&&!clips[i].dryPath.empty())take.addItem(juce::String(int(i+1))+" | "+juce::File(juce::String(clips[i].path)).getFileName()+" | "+juce::String(clips[i].date),int(i+1));
    take.onChange=[this]{update();};if(take.getNumItems()>0)take.setSelectedItemIndex(0,juce::dontSendNotification);
    start.onClick=[this]{try{if(take.getSelectedId()<1)throw std::runtime_error("Select a dry take");run(size_t(take.getSelectedId()-1));status.setText("Choose destination folder. Originals remain unchanged.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    setSize(830,240);update();
   }
   void update(){try{if(take.getSelectedId()<1)throw std::runtime_error("No archived dry take on this channel");details.setText(check(size_t(take.getSelectedId()-1)),juce::dontSendNotification);start.setEnabled(true);}catch(const std::exception& e){details.setText("NOT READY | "+juce::String(e.what()),juce::dontSendNotification);start.setEnabled(false);}}
   void resized()override{auto r=getLocalBounds().reduced(12);header.setBounds(r.removeFromTop(36));take.setBounds(r.removeFromTop(36));details.setBounds(r.removeFromTop(52));start.setBounds(r.removeFromTop(40).removeFromLeft(300));status.setBounds(r);}
  };
  auto valid=[safe,rev,pr]{if(!safe||!safe->mixEditable()||safe->clipRevision!=rev||safe->pluginRevision!=pr)throw std::runtime_error("Session changed; reopen batch reamp");};
  auto prepare=[safe,valid](size_t index){
   valid();const juce::ScopedLock l(safe->lock);auto clips=safe->clipSpecs();auto members=orion::takeMembers(clips,index);
   orion::PrintSelection selected;selected.dry=true;std::array<std::string,16> paths;std::array<bool,16> committed{};
   auto frames=uint64_t(std::floor(safe->session.bars*16*15./safe->session.bpm*safe->sampleRate));
   for(auto& member:members){int i=member.first;if(i<0||i>=int(safe->session.tracks.size()))throw std::runtime_error("Invalid source channel");
    auto& clip=safe->audioClips.at(member.second);if(!orion::fullCompTake(clip,safe->sampleRate,frames))throw std::runtime_error("Use full-length takes matching current device rate and arrangement");
    paths[i]=orion::compSourcePath(clip.spec,true);auto reader=safe->openWave(juce::File(juce::String(paths[i])));if(reader->sampleRate!=safe->sampleRate||uint64_t(reader->lengthInSamples)!=frames||reader->numChannels!=2)throw std::runtime_error("Dry archive format mismatch");
    selected.tracks[i]=true;}
   for(int i=0;i<16;i++)committed[i]=safe->channels[i].committed;
   orion::validateBatchReamp(selected,paths,committed,safe->instrumentRoutes(),int(safe->session.tracks.size()),frames,safe->audioClips.size());safe->checkRecordingDesk(selected,true);return std::make_pair(selected,paths);
  };
  auto panel=std::make_unique<Panel>(clipSpecs(),track,[prepare](size_t index){auto plan=prepare(index);return "READY | "+juce::String(int(plan.first.count()))+" channels | New dry/wet batch archived inactive";},[safe,valid,prepare](size_t index){
   prepare(index);safe->chooser=std::make_unique<juce::FileChooser>("Choose parent folder for reamped takes",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"");
   safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe,valid,prepare,index](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{valid();auto plan=prepare(index);safe->beginPrintSelection(plan.first,f.getResult(),true,{},-1,{},true,false,{},std::move(plan.second));}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION synchronized batch reamp";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showMultitrackPrint(){
  if(!mixEditable()){setInfo("Load an arrangement and stop recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto pluginsRev=pluginRevision;
  if(!deskInitialized){deskSettings.selection.tracks[chosenTrack]=!channels[chosenTrack].committed;deskInitialized=true;}
  struct Meter {bool valid=false,over=false;float input=-120,output=-120;};
  struct ConsoleState {std::array<Meter,16> meters{};bool busy=false,stale=false;double progress=-1;juce::String message;};
  struct Panel final:juce::Component,private juce::Timer {
   std::array<juce::ToggleButton,16> arm;std::array<juce::Label,16> meters;std::array<bool,16> source{};juce::ToggleButton dry{"Archive dry WAVs"},review{"Record for review (do not activate)"},countIn{"Use monitor count-in"};juce::TextButton all{"Arm all live"},none{"Clear arms"},linked{"Arm linked destinations"},start{"Choose folder / record"},reamp{"Reamp dry WAV"};juce::TextButton preflight{"Preflight"},sound{"Soundcheck"},rehearsal{"Rehearse"},halt{"Stop / abort"},takes{"Review takes"},click{"Count-in settings"};juce::Label detail,status,header,activity;double progress=0;juce::ProgressBar captureProgress{progress};bool busy=false,stale=false,chooserPending=false;
   int tracks;std::function<juce::String(orion::RecordingDeskSettings)> check;std::function<orion::PrintSelection(orion::PrintSelection)> complete;std::function<void(orion::RecordingDeskSettings)> run;std::function<void()> reampRun;std::function<std::optional<ConsoleState>()> read;std::function<void(int)> tool;
   Panel(int count,const std::vector<std::string>& names,const std::array<bool,16>& committed,orion::RecordingDeskSettings settings,std::function<juce::String(orion::RecordingDeskSettings)> validate,std::function<orion::PrintSelection(orion::PrintSelection)> closure,std::function<void(orion::RecordingDeskSettings)> fn,std::function<void()> reampFn,std::function<std::optional<ConsoleState>()> rd,std::function<void(int)> tools):tracks(count),check(std::move(validate)),complete(std::move(closure)),run(std::move(fn)),reampRun(std::move(reampFn)),read(std::move(rd)),tool(std::move(tools)){
    for(int i=0;i<tracks;i++){source[i]=!committed[i];addAndMakeVisible(arm[i]);addAndMakeVisible(meters[i]);meters[i].setFont(juce::FontOptions(12.f));meters[i].setText("No measurement",juce::dontSendNotification);arm[i].setButtonText("Track "+juce::String(i+1)+(i<int(names.size())?" / "+juce::String::fromUTF8(names[i].c_str()):"")+(committed[i]?" | COMMITTED":" | LIVE"));arm[i].setEnabled(!committed[i]);arm[i].setToggleState(settings.selection.tracks[i]&&!committed[i],juce::dontSendNotification);arm[i].onClick=[this]{update();};}
    for(auto* c:std::array<juce::Component*,19>{&all,&none,&linked,&start,&detail,&dry,&review,&countIn,&reamp,&status,&header,&preflight,&sound,&rehearsal,&halt,&takes,&click,&activity,&captureProgress})addAndMakeVisible(*c);
    header.setText("RECORDING CONSOLE | Input and post-record-chain peaks are held readings.",juce::dontSendNotification);
    dry.setToggleState(settings.selection.dry,juce::dontSendNotification);review.setToggleState(settings.review,juce::dontSendNotification);countIn.setToggleState(settings.countIn,juce::dontSendNotification);
    all.onClick=[this]{for(int i=0;i<tracks;i++)arm[i].setToggleState(arm[i].isEnabled(),juce::dontSendNotification);update();};none.onClick=[this]{for(auto& a:arm)a.setToggleState(false,juce::dontSendNotification);update();};
    linked.onClick=[this]{try{auto next=complete(selection().selection);for(int i=0;i<tracks;i++)arm[i].setToggleState(next.tracks[i]&&arm[i].isEnabled(),juce::dontSendNotification);update();}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    start.onClick=[this]{try{run(selection());status.setText("Choose a parent folder; a new take folder will be created.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    dry.onClick=review.onClick=countIn.onClick=[this]{update();};reamp.onClick=[this]{reampRun();};
    auto go=[this](int n){try{tool(n);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    preflight.onClick=[go]{go(0);};sound.onClick=[go]{go(1);};rehearsal.onClick=[go]{go(2);};halt.onClick=[go]{go(3);};takes.onClick=[go]{go(4);};click.onClick=[go]{go(5);};
    setSize(1000,315+((tracks+1)/2)*48);update();startTimerHz(5);
   }
   void timerCallback()override{
    try{auto state=read();if(!state)return;bool changed=busy!=state->busy||stale!=state->stale;busy=state->busy;stale=state->stale;progress=state->progress<0?0:state->progress;captureProgress.setVisible(state->progress>=0);
     activity.setText(state->message,juce::dontSendNotification);
     for(int i=0;i<tracks;i++){auto& m=state->meters[i];meters[i].setText(m.valid?"In "+juce::String(m.input,1)+" / Rec "+juce::String(m.output,1)+" dBFS"+(m.over?"  OVER":""):"No measurement",juce::dontSendNotification);meters[i].setColour(juce::Label::textColourId,m.over?juce::Colours::orange:juce::Colours::lightgrey);arm[i].setEnabled(source[i]&&!busy&&!stale);}
     for(auto* c:std::array<juce::Component*,9>{&all,&none,&linked,&dry,&review,&countIn,&reamp,&rehearsal,&click})c->setEnabled(!busy&&!stale);
     preflight.setEnabled(!busy&&!stale);sound.setEnabled(!busy&&!stale);halt.setEnabled(busy&&!stale);takes.setEnabled(!busy);
     if(busy||stale)start.setEnabled(false);
     if(changed&&!busy&&!stale)update();
     if(stale)detail.setText("Session changed. Review takes or reopen console to arm again.",juce::dontSendNotification);
    }catch(const std::exception& e){activity.setText(juce::String(e.what()),juce::dontSendNotification);start.setEnabled(false);stopTimer();}

   }
   orion::RecordingDeskSettings selection()const{orion::RecordingDeskSettings s;s.selection.dry=dry.getToggleState();s.review=review.getToggleState();s.countIn=countIn.getToggleState();for(int i=0;i<tracks;i++)s.selection.tracks[i]=arm[i].getToggleState()&&source[i];return s;}
   void update(){if(busy||stale){start.setEnabled(false);return;}try{detail.setText(check(selection()),juce::dontSendNotification);start.setEnabled(true);}catch(const std::exception& e){detail.setText("NOT READY | "+juce::String(e.what()),juce::dontSendNotification);start.setEnabled(false);}}
   void resized()override{auto r=getLocalBounds().reduced(12);header.setBounds(r.removeFromTop(32));for(int i=0;i<tracks;i+=2){auto row=r.removeFromTop(48);auto cell=row.removeFromLeft(row.getWidth()/2);arm[i].setBounds(cell.removeFromTop(25));meters[i].setBounds(cell.reduced(12,0));if(i+1<tracks){arm[i+1].setBounds(row.removeFromTop(25));meters[i+1].setBounds(row.reduced(12,0));}}auto row=r.removeFromTop(36);all.setBounds(row.removeFromLeft(160).reduced(2));none.setBounds(row.removeFromLeft(130).reduced(2));linked.setBounds(row.removeFromLeft(220).reduced(2));reamp.setBounds(row.reduced(2));row=r.removeFromTop(36);dry.setBounds(row.removeFromLeft(200));review.setBounds(row.removeFromLeft(310));countIn.setBounds(row);auto tools=r.removeFromTop(36);for(auto* b:{&preflight,&sound,&rehearsal,&halt,&takes,&click}){int remaining=6-int(b==&preflight?0:b==&sound?1:b==&rehearsal?2:b==&halt?3:b==&takes?4:5);b->setBounds(tools.removeFromLeft(tools.getWidth()/remaining).reduced(2));}detail.setBounds(r.removeFromTop(32));auto rec=r.removeFromTop(38);start.setBounds(rec.removeFromLeft(260).reduced(2));captureProgress.setBounds(rec.reduced(4));activity.setBounds(r.removeFromTop(35));status.setBounds(r);}
  };
  std::array<bool,16> committed{};for(int i=0;i<16;i++)committed[i]=channels[i].committed;
  auto valid=[safe,rev,pluginsRev]{if(!safe||!safe->mixEditable()||safe->clipRevision!=rev||safe->pluginRevision!=pluginsRev)throw std::runtime_error("Session changed; reopen recording desk");};
  auto panel=std::make_unique<Panel>(int(session.tracks.size()),trackNames,committed,deskSettings,[safe,valid](orion::RecordingDeskSettings settings)->juce::String{
   valid();const juce::ScopedLock l(safe->lock);safe->deskSettings=settings;auto bytes=safe->checkRecordingDesk(settings.selection);
   return "READY | "+juce::String(int(settings.selection.count()))+" tracks | "+juce::String(double(bytes)/1048576.,1)+" MiB estimated | "+(settings.review?"Review first":"Auto-commit");
  },[safe,valid](orion::PrintSelection selected){valid();const juce::ScopedLock l(safe->lock);std::array<bool,16> committed{};for(int i=0;i<16;i++)committed[i]=safe->channels[i].committed;return orion::armLinkedDestinations(selected,committed,safe->instrumentRoutes(),int(safe->session.tracks.size()),safe->clipSpecs());},[safe,valid](orion::RecordingDeskSettings settings){
   valid();{const juce::ScopedLock l(safe->lock);safe->checkRecordingDesk(settings.selection);}
   safe->chooser=std::make_unique<juce::FileChooser>("Choose parent folder for synchronized takes",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"");
   safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe,valid,settings](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{valid();{const juce::ScopedLock l(safe->lock);safe->checkRecordingDesk(settings.selection);}safe->beginPrintSelection(settings.selection,f.getResult(),true,{},-1,{},settings.review,settings.countIn);}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
  },[safe,valid]{try{valid();safe->chooseReamp();}catch(const std::exception& e){if(safe)safe->setInfo(juce::String(e.what()));}},[safe,rev,pluginsRev]()->std::optional<ConsoleState>{
   if(!safe)throw std::runtime_error("Studio closed");const juce::ScopedTryLock l(safe->lock);if(!l.isLocked())return std::nullopt;ConsoleState state;state.stale=!safe->loaded||safe->clipRevision!=rev||safe->pluginRevision!=pluginsRev;state.busy=safe->transport||safe->countIn.active||safe->reviewPlaying||bool(safe->printing)||safe->captureActive.load()||safe->loadingPlugin;
   state.message=safe->info.getText();if(safe->printing){state.progress=1.;for(auto& p:safe->printing->takes){state.progress=std::min(state.progress,orion::streamCaptureFraction(p));if(p.dry)state.progress=std::min(state.progress,orion::streamCaptureFraction(p.dryProgress));}state.message=(safe->printing->failed?"Capture interrupted":safe->countIn.active?"Count-in":"Capture running")+juce::String(" | ")+juce::String(state.progress*100.,1)+"%";}
   else if(safe->countIn.active)state.message="Monitor count-in";else if(safe->transport)state.message=safe->rehearsal?"Rehearsal running":"Playback running";
   if(!state.stale)for(size_t i=0;i<safe->session.tracks.size();i++){auto& c=safe->channels[i];auto& m=state.meters[i];auto& stages=c.soundcheck.stages;m.valid=!c.committed&&stages[0].count&&stages[6].count;m.input=stages[0].peakDb();m.output=stages[6].peakDb();m.over=stages[0].overload||c.soundcheck.overloaded();}return state;
  },[safe,rev,pluginsRev](int id){if(!safe)throw std::runtime_error("Studio closed");if(id==4){if(!safe->mixEditable())throw std::runtime_error("Finish recording first");safe->showTakes();return;}if(!safe->loaded||safe->clipRevision!=rev||safe->pluginRevision!=pluginsRev)throw std::runtime_error("Session changed; reopen recording console");
   if(id==3){const juce::ScopedLock l(safe->lock);safe->resetLocked();safe->setInfo("Transport stopped; an active print will be aborted and partial files retained.");return;}
   if(!safe->mixEditable())throw std::runtime_error("Finish recording first");
   switch(id){case 0:safe->showRecordingPreflight();break;case 1:safe->showSoundcheck();break;case 2:{const juce::ScopedLock l(safe->lock);safe->startRehearsal();break;}case 5:safe->showMonitorClick();break;default:throw std::runtime_error("Unknown console tool");}
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION recording console";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showTape(){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Load an arrangement and stop recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;
  struct Panel final:juce::Component {
   juce::ToggleButton enabled{"Enable tape transport"},noise{"Track noise"},cross{"Adjacent-track crosstalk"};juce::ComboBox preset;
   std::array<juce::Label,5> labels;std::array<juce::Slider,5> values;juce::TextButton apply{"Apply tape"};juce::Label status;std::function<void(orion::TapeSettings)> commit;
   Panel(orion::TapeSettings t,std::function<void(orion::TapeSettings)> fn):commit(std::move(fn)){
    for(auto* c:std::array<juce::Component*,6>{&enabled,&noise,&cross,&preset,&apply,&status})addAndMakeVisible(*c);
    const char* names[]={"Wow (% peak speed)","Flutter (% peak speed)","Noise (dBFS RMS)","Crosstalk (dB)","Noise seed"};
    const double lo[]={0,0,-100,-100,0},hi[]={.5,.2,-45,-20,4294967295.},step[]={.005,.005,1,1,1};
    for(int i=0;i<5;i++){addAndMakeVisible(labels[i]);labels[i].setText(names[i],juce::dontSendNotification);addAndMakeVisible(values[i]);values[i].setSliderStyle(juce::Slider::LinearHorizontal);values[i].setTextBoxStyle(juce::Slider::TextBoxRight,false,120,24);values[i].setRange(lo[i],hi[i],step[i]);}
    preset.addItem("Clean transport",1);preset.addItem("Subtle studio tape",2);preset.addItem("Worn transport",3);preset.setTextWhenNothingSelected("Transport presets");
    preset.onChange=[this]{auto seed=uint32_t(values[4].getValue());switch(preset.getSelectedId()){case 1:load({true,false,false,0,0,-90,-90,seed});break;case 2:load({true,true,true,.08f,.025f,-82,-60,seed});break;case 3:load({true,true,true,.35f,.12f,-65,-42,seed});break;}};
    load(t);status.setText("Printed after recording inserts. No additional saturation or tape EQ.",juce::dontSendNotification);
    apply.onClick=[this]{try{orion::TapeSettings t{enabled.getToggleState(),noise.getToggleState(),cross.getToggleState(),float(values[0].getValue()),float(values[1].getValue()),float(values[2].getValue()),float(values[3].getValue()),uint32_t(values[4].getValue())};orion::validateTape(t);commit(t);status.setText("Saved. Audition, then print linked tracks together.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    setSize(690,350);
   }
   void load(orion::TapeSettings t){enabled.setToggleState(t.enabled,juce::dontSendNotification);noise.setToggleState(t.noise,juce::dontSendNotification);cross.setToggleState(t.crosstalk,juce::dontSendNotification);double v[]={t.wow,t.flutter,t.noiseDb,t.crosstalkDb,double(t.seed)};for(int i=0;i<5;i++)values[i].setValue(v[i],juce::dontSendNotification);}
   void resized()override{auto r=getLocalBounds().reduced(12);auto row=r.removeFromTop(34);enabled.setBounds(row.removeFromLeft(240));preset.setBounds(row);row=r.removeFromTop(34);noise.setBounds(row.removeFromLeft(220));cross.setBounds(row);for(int i=0;i<5;i++){row=r.removeFromTop(34);labels[i].setBounds(row.removeFromLeft(200));values[i].setBounds(row.reduced(3));}apply.setBounds(r.removeFromTop(36).removeFromLeft(150));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>(tape,[safe,rev](orion::TapeSettings t){if(!safe||!safe->loaded||safe->clipRevision!=rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen Tape machine.");const juce::ScopedLock l(safe->lock);if(std::any_of(safe->channels.begin(),safe->channels.end(),[](auto& c){return c.committed;}))throw std::runtime_error("Return committed tracks to source before changing tape settings.");safe->tape=t;safe->resetLocked();});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="Shared multitrack tape transport";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showSoundcheck(){
  if(!loaded||printing||captureActive.load()||loadingPlugin||channels[chosenTrack].committed){setInfo("Choose a live source track and stop recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;int track=chosenTrack;
  struct Panel final:juce::Component,private juce::Timer{
   std::array<juce::Slider,3> values;std::array<juce::Label,7> meters;juce::Label heading,status,recommend;
   juce::ToggleButton guard{"Abort armed print on recording-stage overload"};juce::TextButton apply{"Apply trim"},run{"Run soundcheck"},stop{"Stop / hold readings"},use{"Use suggested cut"};
   std::function<void(orion::SoundcheckSettings,bool)> action;std::function<void()> halt;std::function<std::array<orion::RecordLevel,7>()> read;
   Panel(orion::SoundcheckSettings s,std::function<void(orion::SoundcheckSettings,bool)> a,std::function<void()> h,std::function<std::array<orion::RecordLevel,7>()> r):action(std::move(a)),halt(std::move(h)),read(std::move(r)){
    for(auto* c:std::array<juce::Component*,8>{&guard,&apply,&run,&stop,&use,&heading,&status,&recommend})addAndMakeVisible(*c);
    for(auto& m:meters)addAndMakeVisible(m);double lo[]={-24,-24,-12},hi[]={24,-12,-1},v[]={s.trimDb,s.referenceDb,s.ceilingDb};
    for(int i=0;i<3;i++){auto& x=values[i];addAndMakeVisible(x);x.setRange(lo[i],hi[i],.1);x.setValue(v[i],juce::dontSendNotification);x.setSliderStyle(juce::Slider::LinearHorizontal);x.setTextBoxStyle(juce::Slider::TextBoxRight,false,72,25);}
    guard.setToggleState(s.guard,juce::dontSendNotification);heading.setText("Recording calibration / not mixer gain",juce::dontSendNotification);
    apply.onClick=[this]{submit(false);};run.onClick=[this]{submit(true);};stop.onClick=[this]{try{halt();status.setText("Stopped; readings held until next pass.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    use.onClick=[this]{auto m=read();if(m[0].count)values[0].setValue(orion::suggestedTrim(settings(),m[0]),juce::dontSendNotification);};setSize(820,525);startTimerHz(5);
   }
   orion::SoundcheckSettings settings()const{return {float(values[0].getValue()),float(values[1].getValue()),float(values[2].getValue()),guard.getToggleState()};}
   void submit(bool play){try{action(settings(),play);status.setText(play?"Soundcheck running from arrangement start; no files written.":"Saved. Run soundcheck again to confirm.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void timerCallback()override{auto m=read();auto cfg=settings();const char* names[]={"Mic input","Preamp output","Record FX 1","Record FX 2","Record FX 3","Record FX 4","Tape / print"};
    for(int i=0;i<7;i++){auto& v=m[i];meters[i].setText(juce::String(names[i])+"  |  "+(v.count?"Peak "+juce::String(v.peakDb(),1)+" dBFS   RMS "+juce::String(v.rmsDb(),1)+" dBFS   VU "+juce::String(v.vuDb(cfg.referenceDb),1)+(v.overload?"  OVER":""):"No measurement"),juce::dontSendNotification);meters[i].setColour(juce::Label::textColourId,v.overload?juce::Colours::orange:juce::Colours::lightgrey);}
    recommend.setText(m[0].count&&m[0].peak>1e-6f?"Suggested preamp trim "+juce::String(orion::suggestedTrim(cfg,m[0]),1)+" dB (cut only; check downstream FX separately)":"No usable input reading. Run soundcheck.",juce::dontSendNotification);
   }
   void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff181e1c));g.setColour(juce::Colours::lightgrey);const char* n[]={"Preamp trim (dB)","0 VU reference (dBFS RMS)","Peak ceiling (dBFS)"};for(int i=0;i<3;i++)g.drawText(n[i],12,49+i*34,225,28,juce::Justification::centredLeft);}
   void resized()override{heading.setBounds(12,10,790,30);for(int i=0;i<3;i++)values[i].setBounds(245,49+i*34,550,28);guard.setBounds(12,153,790,28);for(int i=0;i<7;i++)meters[i].setBounds(12,188+i*32,790,30);recommend.setBounds(12,414,790,30);apply.setBounds(12,450,135,30);run.setBounds(155,450,170,30);stop.setBounds(333,450,180,30);use.setBounds(521,450,180,30);status.setBounds(12,485,790,30);}
  };
  auto panel=std::make_unique<Panel>(channels[track].calibration,[safe,rev,track](orion::SoundcheckSettings cfg,bool play){
   if(!safe||!safe->loaded||safe->clipRevision!=rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen soundcheck.");
   orion::validateSoundcheck(cfg);const juce::ScopedLock l(safe->lock);auto& c=safe->channels[track];if(c.committed)throw std::runtime_error("Return the committed track to source first.");safe->resetLocked();c.calibration=cfg;c.soundcheck.clear();if(play&&!safe->startLocked())throw std::runtime_error("Playback could not start.");
  },[safe,rev]{if(!safe||safe->clipRevision!=rev||safe->printing||safe->captureActive.load())throw std::runtime_error("Session changed or recording active.");const juce::ScopedLock l(safe->lock);safe->resetLocked();},[safe,rev,track]()->std::array<orion::RecordLevel,7>{if(!safe||safe->clipRevision!=rev)return {};const juce::ScopedTryLock l(safe->lock);if(!l.isLocked())return {};return safe->channels[track].soundcheck.stages;});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION recording soundcheck";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showMicrophones(){
  if(!loaded||printing||captureActive.load()||loadingPlugin||channels[chosenTrack].committed){setInfo("Choose a live source channel and stop recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;int track=chosenTrack;
  struct Panel final:juce::Component,private juce::Timer{
   juce::ToggleButton enabled{"Enable virtual microphones"};juce::ComboBox technique,preset;juce::Slider width;juce::Label widthLabel,heading,status,meter;
   std::array<juce::ComboBox,2> profile,pattern;std::array<juce::ToggleButton,2> invert;std::array<std::array<juce::Slider,4>,2> values;
   juce::TextButton apply{"Apply / audition with Play"};std::function<void(orion::MicSettings)> save;std::function<juce::String()> read;
   Panel(orion::MicSettings s,std::function<void(orion::MicSettings)> fn,std::function<juce::String()> get):save(std::move(fn)),read(std::move(get)){
    for(auto* c:std::array<juce::Component*,8>{&enabled,&technique,&preset,&width,&widthLabel,&heading,&status,&apply})addAndMakeVisible(*c);addAndMakeVisible(meter);
    const char* names[]={"Mono","XY","AB","ORTF","Blumlein","Mid-side"};for(int i=0;i<6;i++){technique.addItem(names[i],i+1);preset.addItem(names[i],i+1);}preset.setTextWhenNothingSelected("Load stereo preset");
    heading.setText("Generic pickup models / not measured microphone emulations",juce::dontSendNotification);widthLabel.setText("Stereo width",juce::dontSendNotification);width.setRange(0,2,.01);width.setSliderStyle(juce::Slider::LinearHorizontal);width.setTextBoxStyle(juce::Slider::TextBoxRight,false,64,24);
    const char* types[]={"Neutral","Dynamic","Condenser","Ribbon"};const char* patterns[]={"Omni","Cardioid","Figure of eight"};
    for(int k=0;k<2;k++){addAndMakeVisible(profile[k]);addAndMakeVisible(pattern[k]);addAndMakeVisible(invert[k]);invert[k].setButtonText("Invert polarity");for(int i=0;i<4;i++)profile[k].addItem(types[i],i+1);for(int i=0;i<3;i++)pattern[k].addItem(patterns[i],i+1);
     double lo[]={-24,.05,-180,0},hi[]={18,3,180,10},step[]={.1,.01,1,.01};for(int i=0;i<4;i++){auto& v=values[k][i];addAndMakeVisible(v);v.setRange(lo[i],hi[i],step[i]);v.setSliderStyle(juce::Slider::LinearHorizontal);v.setTextBoxStyle(juce::Slider::TextBoxRight,false,70,24);}}
    preset.onChange=[this]{if(preset.getSelectedId()>0)load(orion::micPreset(preset.getSelectedId()-1));};
    apply.onClick=[this]{try{orion::MicSettings s;s.enabled=enabled.getToggleState();s.technique=technique.getSelectedId()-1;s.width=float(width.getValue());for(int k=0;k<2;k++)s.mic[k]={profile[k].getSelectedId()-1,pattern[k].getSelectedId()-1,float(values[k][0].getValue()),float(values[k][1].getValue()),float(values[k][2].getValue()),float(values[k][3].getValue()),invert[k].getToggleState()};orion::validateMic(s);save(s);status.setText("Saved. Play to audition; commit to record.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    load(s);setSize(780,480);startTimerHz(5);
   }
   void load(const orion::MicSettings& s){enabled.setToggleState(s.enabled,juce::dontSendNotification);technique.setSelectedId(s.technique+1,juce::dontSendNotification);width.setValue(s.width,juce::dontSendNotification);for(int k=0;k<2;k++){auto& m=s.mic[k];profile[k].setSelectedId(m.profile+1,juce::dontSendNotification);pattern[k].setSelectedId(m.pattern+1,juce::dontSendNotification);invert[k].setToggleState(m.invert,juce::dontSendNotification);double v[]={m.gainDb,m.distance,m.angle,m.delayMs};for(int i=0;i<4;i++)values[k][i].setValue(v[i],juce::dontSendNotification);}}
   void timerCallback()override{meter.setText(read(),juce::dontSendNotification);}
   void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff181e1c));g.setColour(juce::Colours::lightgrey);g.drawText("Microphone A / Mid",150,130,280,25,juce::Justification::centredLeft);g.drawText("Microphone B / Side",460,130,280,25,juce::Justification::centredLeft);const char* n[]={"Gain (dB)","Distance (m)","Angle (deg)","Delay (ms)"};for(int i=0;i<4;i++)g.drawText(n[i],12,235+i*32,130,28,juce::Justification::centredLeft);}
   void resized()override{heading.setBounds(12,10,750,28);enabled.setBounds(12,44,260,32);technique.setBounds(280,44,220,32);preset.setBounds(510,44,250,32);widthLabel.setBounds(12,84,130,30);width.setBounds(150,84,610,30);for(int k=0;k<2;k++){int x=150+k*310;profile[k].setBounds(x,160,290,30);pattern[k].setBounds(x,195,290,30);for(int i=0;i<4;i++)values[k][i].setBounds(x,235+i*32,290,28);invert[k].setBounds(x,366,290,26);}apply.setBounds(12,402,245,30);meter.setBounds(265,402,500,30);status.setBounds(12,439,750,30);}
  };
  auto panel=std::make_unique<Panel>(channels[track].microphones,[safe,rev,track](orion::MicSettings s){
   if(!safe||!safe->loaded||safe->clipRevision!=rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen microphone locker.");
   const juce::ScopedLock l(safe->lock);if(safe->channels[track].committed)throw std::runtime_error("Return the committed track to source first.");safe->channels[track].microphones=s;safe->resetLocked();
  },[safe,rev,track]()->juce::String{if(!safe||safe->clipRevision!=rev)return "Session changed";const juce::ScopedTryLock l(safe->lock);if(!l.isLocked())return "Meter updating";auto& m=safe->channels[track].micStrip;if(!safe->transport||!m.hasSignal())return "Phase correlation: no signal";auto v=m.correlation();return "Phase correlation "+juce::String(v,2)+(v<-.1f?" / check mono compatibility":"");});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION microphone locker";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showRoom(){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Load an arrangement and stop recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;
  struct Panel final:juce::Component {
   juce::ToggleButton enabled{"Enable shared room"},emits{"Emit sound"},mic{"Receive room"};
   juce::ComboBox selection,preset;std::array<juce::Label,12> labels;std::array<juce::Slider,12> values;juce::TextButton apply{"Apply room"},reset{"Reset positions"};juce::Label status;
   orion::RoomSettings room;std::array<orion::RoomPlacement,16> placements;std::vector<std::string> names;int tracks,selected=0;
   std::function<void(orion::RoomSettings,std::array<orion::RoomPlacement,16>)> commit;
   Panel(orion::RoomSettings r,std::array<orion::RoomPlacement,16> ps,int count,int current,std::vector<std::string> ns,std::function<void(orion::RoomSettings,std::array<orion::RoomPlacement,16>)> fn):room(r),placements(ps),names(std::move(ns)),tracks(count),selected(current),commit(std::move(fn)){
    for(auto* c:std::array<juce::Component*,8>{&enabled,&emits,&mic,&selection,&preset,&apply,&reset,&status})addAndMakeVisible(*c);
    const char* text[]={"Width (m)","Depth (m)","Spill (%)","Wall reflection (%)","Absorption (%)","Source X (%)","Source Y (%)","Mic X (%)","Mic Y (%)","Mic angle (deg)","Directionality (%)","Isolation (dB)"};
    const double lo[]={3,3,0,0,0,0,0,0,0,-180,0,0},hi[]={15,15,50,80,100,100,100,100,100,180,100,60},step[]={.1,.1,.1,1,1,1,1,1,1,1,1,1};
    for(int i=0;i<12;i++){addAndMakeVisible(labels[i]);labels[i].setText(text[i],juce::dontSendNotification);addAndMakeVisible(values[i]);values[i].setSliderStyle(juce::Slider::LinearHorizontal);values[i].setTextBoxStyle(juce::Slider::TextBoxRight,false,72,24);values[i].setRange(lo[i],hi[i],step[i]);values[i].onValueChange=[this]{repaint();};}
    for(int i=0;i<tracks;i++)selection.addItem("Track "+juce::String(i+1)+(i<int(names.size())?" / "+juce::String::fromUTF8(names[i].c_str()):""),i+1);
    selection.setSelectedId(selected+1,juce::dontSendNotification);selection.onChange=[this]{storePosition();selected=std::max(0,selection.getSelectedId()-1);loadPosition();repaint();};
    preset.addItem("Small dry studio",1);preset.addItem("Medium live room",2);preset.addItem("Scoring stage",3);preset.addItem("Isolation room",4);preset.setTextWhenNothingSelected("Room presets");
    preset.onChange=[this]{switch(preset.getSelectedId()){case 1:room={true,5,4,.08f,.18f,.8f};break;case 2:room={true,8,6,.12f,.35f,.4f};break;case 3:room={true,15,12,.18f,.55f,.25f};break;case 4:room={true,4,3,.025f,.08f,.95f};break;default:return;}loadRoom();repaint();};
    reset.onClick=[this]{for(int i=0;i<tracks;i++)placements[i]=orion::defaultPlacement(i);loadPosition();repaint();};
    enabled.onClick=[this]{repaint();};emits.onClick=[this]{repaint();};mic.onClick=[this]{repaint();};
    apply.onClick=[this]{try{storeRoom();storePosition();orion::validateRoom(room);for(int i=0;i<tracks;i++)orion::validatePlacement(placements[i]);commit(room,placements);status.setText("Room saved. Play to audition; print linked recording channels together.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    loadRoom();loadPosition();status.setText("Room paths add to manual spill. Disable redundant plugin room ambience.",juce::dontSendNotification);setSize(920,595);
   }
   void loadRoom(){enabled.setToggleState(room.enabled,juce::dontSendNotification);double v[]={room.width,room.depth,100*room.spill,100*room.reflection,100*room.absorption};for(int i=0;i<5;i++)values[i].setValue(v[i],juce::dontSendNotification);}
   void storeRoom(){room={enabled.getToggleState(),float(values[0].getValue()),float(values[1].getValue()),float(values[2].getValue()/100),float(values[3].getValue()/100),float(values[4].getValue()/100)};}
   orion::RoomPlacement current()const{return {emits.getToggleState(),mic.getToggleState(),float(values[5].getValue()/100),float(values[6].getValue()/100),float(values[7].getValue()/100),float(values[8].getValue()/100),float(values[9].getValue()),float(values[10].getValue()/100),float(values[11].getValue())};}
   void storePosition(){placements[selected]=current();}
   void loadPosition(){auto p=placements[selected];emits.setToggleState(p.source,juce::dontSendNotification);mic.setToggleState(p.mic,juce::dontSendNotification);double v[]={100*p.sx,100*p.sy,100*p.mx,100*p.my,p.angle,100*p.directional,p.isolation};for(int i=0;i<7;i++)values[i+5].setValue(v[i],juce::dontSendNotification);}
   juce::Rectangle<float> floor()const{auto area=juce::Rectangle<float>(474,75,425,385);float ratio=float(values[0].getValue()/std::max(3.,values[1].getValue()));float w=std::min(area.getWidth(),area.getHeight()*ratio),h=w/ratio;return area.withSizeKeepingCentre(w,h);}
   void paint(juce::Graphics& g)override{
    auto r=floor();g.setColour(juce::Colour(0xff273b34));g.fillRoundedRectangle(r,4);g.setColour(juce::Colour(0xff78988a));g.drawRoundedRectangle(r,4,2);
    auto pos=[&](float x,float y){return juce::Point<float>(r.getX()+x*r.getWidth(),r.getY()+y*r.getHeight());};
    for(int i=0;i<tracks;i++){auto p=i==selected?current():placements[i];auto src=pos(p.sx,p.sy),m=pos(p.mx,p.my);if(p.source){g.setColour(juce::Colour(i==selected?0xffd4bd86:0xff7caa94));g.fillEllipse(src.x-6,src.y-6,12,12);g.setColour(juce::Colours::white);g.drawText(juce::String(i+1),int(src.x)+8,int(src.y)-9,24,18,juce::Justification::centredLeft);}
     if(p.mic){g.setColour(juce::Colour(0xffb7c8e8));g.drawEllipse(m.x-5,m.y-5,10,10,1.5f);float a=p.angle*3.14159265f/180;g.drawLine(m.x,m.y,m.x+16*std::cos(a),m.y+16*std::sin(a),1.5f);}
    }g.setColour(juce::Colours::lightgrey);g.drawText("Filled: source   /   Ring: microphone   /   Line: direction",475,470,425,32,juce::Justification::centred);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);auto left=r.removeFromLeft(445);auto row=left.removeFromTop(34);enabled.setBounds(row.removeFromLeft(200));preset.setBounds(row);for(int i=0;i<5;i++){row=left.removeFromTop(32);labels[i].setBounds(row.removeFromLeft(180));values[i].setBounds(row);}selection.setBounds(left.removeFromTop(34));row=left.removeFromTop(32);emits.setBounds(row.removeFromLeft(200));mic.setBounds(row);for(int i=5;i<12;i++){row=left.removeFromTop(32);labels[i].setBounds(row.removeFromLeft(180));values[i].setBounds(row);}row=left.removeFromTop(34);apply.setBounds(row.removeFromLeft(145));reset.setBounds(row.removeFromLeft(150));status.setBounds(12,550,getWidth()-24,35);}
  };
  std::array<orion::RoomPlacement,16> ps;for(int i=0;i<16;i++)ps[i]=channels[i].placement;
  auto panel=std::make_unique<Panel>(room,ps,int(session.tracks.size()),chosenTrack,trackNames,[safe,rev](orion::RoomSettings r,std::array<orion::RoomPlacement,16> ps){
   if(!safe||!safe->loaded||safe->clipRevision!=rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen Live room.");
   const juce::ScopedLock l(safe->lock);if(std::any_of(safe->channels.begin(),safe->channels.end(),[](auto& c){return c.committed;}))throw std::runtime_error("Return committed recordings to source before changing room geometry.");
   safe->room=r;for(int i=0;i<16;i++)safe->channels[i].placement=ps[i];safe->resetLocked();
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="Shared live room / source and microphone placement";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showBleed(){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Load an arrangement and stop recording first.");return;}
  int target=chosenTrack;auto rev=clipRevision;auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component {
   juce::ComboBox source;std::array<juce::Label,5> labels;std::array<juce::Slider,5> values;juce::ToggleButton invert{"Invert polarity"};juce::TextButton apply{"Apply route"},off{"Disable route"};juce::Label status,detail;orion::BleedRow routes;int target;std::function<void(int,orion::BleedRoute)> commit;
   Panel(int t,int tracks,const std::vector<std::string>& names,orion::BleedRow row,std::function<void(int,orion::BleedRoute)> fn):routes(row),target(t),commit(std::move(fn)){
    addAndMakeVisible(source);for(int i=0;i<tracks;i++)if(i!=t)source.addItem("Track "+juce::String(i+1)+(i<int(names.size())?" / "+juce::String::fromUTF8(names[i].c_str()):""),i+1);
    const char* names2[]={"Spill level (%)","Propagation delay (ms)","Low-pass (Hz)","High-pass (Hz)","Pan"};const double low[]={0,0,200,0,-1},high[]={100,100,20000,2000,1},step[]={.1,.1,10,10,.01};
    for(int k=0;k<5;k++){addAndMakeVisible(labels[k]);labels[k].setText(names2[k],juce::dontSendNotification);addAndMakeVisible(values[k]);values[k].setSliderStyle(juce::Slider::LinearHorizontal);values[k].setTextBoxStyle(juce::Slider::TextBoxRight,false,90,24);values[k].setRange(low[k],high[k],step[k]);}
    for(auto* c:std::array<juce::Component*,5>{&invert,&apply,&off,&status,&detail})addAndMakeVisible(*c);
    detail.setText("Incoming spill before recording inserts. Faders and detector sidechains are independent.",juce::dontSendNotification);
    source.onChange=[this]{load();};apply.onClick=[this]{save(false);};off.onClick=[this]{save(true);};
    if(source.getNumItems())source.setSelectedItemIndex(0,juce::dontSendNotification);load();setSize(690,350);
   }
   void load(){int i=source.getSelectedId()-1;apply.setEnabled(i>=0);off.setEnabled(i>=0);if(i<0){status.setText("At least two tracks are required.",juce::dontSendNotification);return;}auto r=routes[i];double v[]={100*r.gain,r.delayMs,r.lowpass,r.highpass,r.pan};for(int k=0;k<5;k++)values[k].setValue(v[k],juce::dontSendNotification);invert.setToggleState(r.invert,juce::dontSendNotification);summary();}
   void summary(){int count=0;for(auto& r:routes)count+=r.gain>0;status.setText(juce::String(count)+" active incoming microphone paths.",juce::dontSendNotification);}
   void save(bool disable){try{int i=source.getSelectedId()-1;if(i<0)return;orion::BleedRoute r{disable?0.f:float(values[0].getValue()/100),float(values[1].getValue()),float(values[2].getValue()),float(values[3].getValue()),float(values[4].getValue()),invert.getToggleState()};commit(i,r);routes[i]=r;load();}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void resized()override{auto r=getLocalBounds().reduced(12);source.setBounds(r.removeFromTop(34));for(int k=0;k<5;k++){auto row=r.removeFromTop(34);labels[k].setBounds(row.removeFromLeft(190));values[k].setBounds(row.reduced(3));}auto row=r.removeFromTop(34);invert.setBounds(row.removeFromLeft(180));apply.setBounds(row.removeFromLeft(150).reduced(3));off.setBounds(row.removeFromLeft(150).reduced(3));status.setBounds(r.removeFromTop(30));detail.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>(target,int(session.tracks.size()),trackNames,channels[target].bleed,[safe,target,rev](int source,orion::BleedRoute route){
   if(!safe||!safe->loaded||safe->clipRevision!=rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen Mic bleed.");
   orion::validateBleed(route,source,target,int(safe->session.tracks.size()));const juce::ScopedLock l(safe->lock);
   if(safe->channels[target].committed)throw std::runtime_error("Return the destination to source before editing microphone spill.");
   if(route.gain>0&&safe->channels[source].committed)throw std::runtime_error("Return the spill source to live playback first.");
   safe->channels[target].bleed[source]=route;safe->resetLocked();
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="Incoming microphone bleed / Track "+juce::String(target+1);o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showControlRoom(){
  if(printing||captureActive.load()||loadingPlugin){setInfo("Finish recording before changing control-room settings.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component{
   std::array<juce::Label,3> labels;std::array<juce::Slider,3> gains;juce::ToggleButton saturate{"Legacy soft saturation"},mono{"Mono"},dim{"Dim -20 dB"},mute{"Monitor mute"};juce::TextButton apply{"Apply"};juce::Label status;std::function<void(orion::MasterSettings,float,bool,bool,bool)> commit;
   Panel(orion::MasterSettings s,float monitor,bool m,bool d,bool muted,std::function<void(orion::MasterSettings,float,bool,bool,bool)> fn):commit(std::move(fn)){
    const char* names[]={"Pre-master gain","Post-plugin trim","Monitor volume"};double initial[]={s.input,s.output,monitor};for(int i=0;i<3;i++){addAndMakeVisible(labels[i]);labels[i].setText(names[i],juce::dontSendNotification);addAndMakeVisible(gains[i]);gains[i].setSliderStyle(juce::Slider::LinearHorizontal);gains[i].setTextBoxStyle(juce::Slider::TextBoxRight,false,72,24);gains[i].setRange(0,i==2?1:4,.01);gains[i].setValue(initial[i],juce::dontSendNotification);}
    for(auto* c:std::array<juce::Component*,6>{&saturate,&mono,&dim,&mute,&apply,&status})addAndMakeVisible(*c);
    saturate.setToggleState(s.legacySaturation,juce::dontSendNotification);mono.setToggleState(m,juce::dontSendNotification);dim.setToggleState(d,juce::dontSendNotification);mute.setToggleState(muted,juce::dontSendNotification);
    status.setText("Monitor controls do not affect recorded files. New projects use transparent processing.",juce::dontSendNotification);
    apply.onClick=[this]{try{orion::MasterSettings s{float(gains[0].getValue()),float(gains[1].getValue()),saturate.getToggleState()};orion::validateMaster(s);commit(s,float(gains[2].getValue()),mono.getToggleState(),dim.getToggleState(),mute.getToggleState());status.setText("Applied.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    setSize(650,270);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);for(int i=0;i<3;i++){auto row=r.removeFromTop(36);labels[i].setBounds(row.removeFromLeft(170));gains[i].setBounds(row);}saturate.setBounds(r.removeFromTop(32));auto row=r.removeFromTop(32);mono.setBounds(row.removeFromLeft(120));dim.setBounds(row.removeFromLeft(150));mute.setBounds(row);apply.setBounds(r.removeFromTop(36).removeFromLeft(130));status.setBounds(r);}
  };
  auto panel=std::make_unique<Panel>(mastering,monitorGain,monitorMono,monitorDim,monitorMute,[safe](orion::MasterSettings s,float g,bool m,bool d,bool mute){if(!safe||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Finish recording first.");const juce::ScopedLock l(safe->lock);safe->recordMixEdit();safe->mastering=s;safe->monitorGain=g;safe->monitorMono=m;safe->monitorDim=d;safe->monitorMute=mute;safe->overload=false;});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="Control room / mastering";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showGroups(){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Load an arrangement and stop recording first.");return;}
  auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;auto track=chosenTrack;
  struct Panel final:juce::Component {
   juce::ComboBox route;std::array<juce::TextEditor,4> names;std::array<juce::Slider,4> gains;std::array<juce::ToggleButton,4> mutes;juce::TextButton apply{"Apply"};juce::Label status;std::function<void(int,std::array<orion::GroupSettings,4>)> commit;
   Panel(int current,const std::array<orion::GroupSettings,4>& settings,std::function<void(int,std::array<orion::GroupSettings,4>)> fn):commit(std::move(fn)){
    addAndMakeVisible(route);route.addItem("Direct to master",1);for(int i=0;i<4;i++)route.addItem("Group "+juce::String(i+1)+" / "+juce::String::fromUTF8(settings[i].name.c_str()),i+2);route.setSelectedId(current+2,juce::dontSendNotification);
    for(int i=0;i<4;i++){addAndMakeVisible(names[i]);names[i].setText(juce::String::fromUTF8(settings[i].name.c_str()));addAndMakeVisible(gains[i]);gains[i].setSliderStyle(juce::Slider::LinearHorizontal);gains[i].setTextBoxStyle(juce::Slider::TextBoxRight,false,70,24);gains[i].setRange(0,2,.01);gains[i].setValue(settings[i].gain,juce::dontSendNotification);addAndMakeVisible(mutes[i]);mutes[i].setButtonText("Mute");mutes[i].setToggleState(settings[i].mute,juce::dontSendNotification);}
    addAndMakeVisible(apply);addAndMakeVisible(status);status.setText("Group insert slots are in the plugin selector. Sends remain parallel to the groups.",juce::dontSendNotification);
    apply.onClick=[this]{try{std::array<orion::GroupSettings,4> s;for(int i=0;i<4;i++){s[i]={names[i].getText().toStdString(),float(gains[i].getValue()),mutes[i].getToggleState()};orion::validateGroup(s[i]);}commit(route.getSelectedId()-2,s);status.setText("Group routing saved. Play to audition.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    setSize(650,300);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);route.setBounds(r.removeFromTop(34));for(int i=0;i<4;i++){auto row=r.removeFromTop(38);names[i].setBounds(row.removeFromLeft(200).reduced(3));gains[i].setBounds(row.removeFromLeft(300));mutes[i].setBounds(row);}apply.setBounds(r.removeFromTop(38).removeFromLeft(130));status.setBounds(r);}
  };
  std::array<orion::GroupSettings,4> gs;for(int i=0;i<4;i++)gs[i]=groups[i].settings;
  auto panel=std::make_unique<Panel>(channels[track].group,gs,[safe,track,rev](int route,std::array<orion::GroupSettings,4> settings){if(!safe||safe->clipRevision!=rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen group settings.");orion::validateGroupRoute(route);const juce::ScopedLock l(safe->lock);safe->recordMixEdit();safe->channels[track].group=route;for(int i=0;i<4;i++)safe->groups[i].settings=settings[i];safe->resetLocked();});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="Group routing / Track "+juce::String(track+1);o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showSidechain(){
  int track=chosenTrack,slot=slotChoice.getSelectedId()-2;
  if(!loaded||slot<0||slot>=2||printing||captureActive.load()||loadingPlugin){setInfo("Choose Mix FX 1 or 2 and stop recording first.");return;}
  auto current=channels[track].sidechains[slot];auto safe=juce::Component::SafePointer<Player>(this);auto rev=clipRevision;
  struct KeyPanel final:juce::Component{
   juce::ComboBox source;juce::Slider gain;juce::Label label,status;juce::TextButton apply{"Apply routing"};std::function<void(orion::Sidechain)> commit;
   KeyPanel(int track,int count,const std::vector<std::string>& names,orion::Sidechain cfg,std::function<void(orion::Sidechain)> fn):commit(std::move(fn)){
    for(auto* c:std::array<juce::Component*,5>{&source,&gain,&label,&status,&apply})addAndMakeVisible(*c);
    source.addItem("Off",1);for(int i=0;i<count;i++)if(i!=track)source.addItem("Track "+juce::String(i+1)+(i<int(names.size())?" / "+juce::String(names[i]):""),i+2);
    source.setSelectedId(cfg.source<0?1:cfg.source+2,juce::dontSendNotification);
    label.setText("Detector gain",juce::dontSendNotification);gain.setRange(0,2,.01);gain.setValue(cfg.gain,juce::dontSendNotification);gain.setSliderStyle(juce::Slider::LinearHorizontal);gain.setTextBoxStyle(juce::Slider::TextBoxRight,false,72,24);
    status.setText("Post-recording / pre-mix / pre-fader key. Not audible in the target channel.",juce::dontSendNotification);
    apply.onClick=[this]{try{commit({source.getSelectedId()-2,float(gain.getValue())});status.setText("Saved. Enable external sidechain inside the plugin.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    setSize(650,190);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);source.setBounds(r.removeFromTop(34));auto row=r.removeFromTop(36);label.setBounds(row.removeFromLeft(150));gain.setBounds(row);apply.setBounds(r.removeFromTop(38).removeFromLeft(160));status.setBounds(r);}
  };
  auto panel=std::make_unique<KeyPanel>(track,int(session.tracks.size()),trackNames,current,[safe,track,slot,rev](orion::Sidechain cfg){
   if(!safe||!safe->loaded||safe->clipRevision!=rev||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen Sidechain.");
   orion::validateSidechain(cfg,int(safe->session.tracks.size()),track);
   const juce::ScopedLock l(safe->lock);auto& sl=safe->channels[track].fx[slot];if(cfg.source>=0&&(!sl.ready||!sl.instance||sl.instance->getTotalNumInputChannels()<3))throw std::runtime_error("This plugin has no enabled auxiliary input.");
   safe->channels[track].sidechains[slot]=cfg;safe->resetLocked();
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="External sidechain / Track "+juce::String(track+1)+" / Mix FX "+juce::String(slot+1);o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showPerformer(){
  if(!loaded||printing||captureActive.load()||loadingPlugin){setInfo("Load an arrangement and stop recording first.");return;}
  int track=chosenTrack;auto revision=clipRevision;auto safe=juce::Component::SafePointer<Player>(this);
  struct PerformancePanel final:juce::Component{
   juce::ToggleButton enabled{"Humanise performance"};std::array<juce::Label,9> labels;std::array<juce::Slider,9> values;juce::TextButton apply{"Apply"},variation{"New variation"},natural{"Natural"},tight{"Tight"},loose{"Loose"};juce::Label status;
   std::function<void(orion::Performer,uint32_t)> commit;
   PerformancePanel(orion::Performer p,uint32_t ensemble,std::function<void(orion::Performer,uint32_t)> fn):commit(std::move(fn)){
    addAndMakeVisible(enabled);enabled.setToggleState(p.enabled,juce::dontSendNotification);
    const char* names[]={"Shared groove (ms)","Individual timing (ms)","Ahead / behind (ms)","Velocity variation","Phrase dynamics","Note length variation (%)","Swing (% of step)","Performer seed","Ensemble seed"};
    const double low[]={0,0,-40,0,0,0,0,0,0},high[]={30,30,40,20,20,30,35,4294967295.0,4294967295.0},initial[]={p.groove,p.timing,p.offset,p.velocity,p.phrasing,p.length,p.swing,double(p.seed),double(ensemble)};
    for(int k=0;k<9;k++){addAndMakeVisible(labels[k]);labels[k].setText(names[k],juce::dontSendNotification);addAndMakeVisible(values[k]);values[k].setSliderStyle(juce::Slider::LinearHorizontal);values[k].setTextBoxStyle(juce::Slider::TextBoxRight,false,120,24);values[k].setRange(low[k],high[k],k>=7?1:.5);values[k].setValue(initial[k],juce::dontSendNotification);}
    for(auto* b:{&apply,&variation,&natural,&tight,&loose})addAndMakeVisible(*b);addAndMakeVisible(status);
    auto preset=[this](double g,double t,double v,double p,double len){enabled.setToggleState(true,juce::dontSendNotification);double a[]={g,t,0,v,p,len,0};for(int k=0;k<7;k++)values[k].setValue(a[k],juce::dontSendNotification);};
    natural.onClick=[preset]{preset(6,4,5,5,4);};tight.onClick=[preset]{preset(2,1,2,2,2);};loose.onClick=[preset]{preset(12,9,10,8,10);};
    variation.onClick=[this]{values[7].setValue(double(orion::performanceHash(uint32_t(values[7].getValue())+1u)),juce::dontSendNotification);enabled.setToggleState(true,juce::dontSendNotification);};
    apply.onClick=[this]{try{orion::Performer p;p.enabled=enabled.getToggleState();p.groove=float(values[0].getValue());p.timing=float(values[1].getValue());p.offset=float(values[2].getValue());p.velocity=float(values[3].getValue());p.phrasing=float(values[4].getValue());p.length=float(values[5].getValue());p.swing=float(values[6].getValue());p.seed=uint32_t(values[7].getValue());orion::validatePerformer(p);commit(p,uint32_t(values[8].getValue()));status.setText("Applied. Play to audition the same interpretation.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    status.setText("Original notes stay unchanged. Ensemble seed affects all enabled performers.",juce::dontSendNotification);setSize(690,460);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);enabled.setBounds(r.removeFromTop(30));for(int k=0;k<9;k++){auto row=r.removeFromTop(34);labels[k].setBounds(row.removeFromLeft(195));values[k].setBounds(row.reduced(3));}auto row=r.removeFromTop(36);for(auto* b:{&tight,&natural,&loose,&variation,&apply})b->setBounds(row.removeFromLeft(125).reduced(3));status.setBounds(r);}
  };
  auto panel=std::make_unique<PerformancePanel>(channels[track].performer,ensembleSeed,[safe,track,revision](orion::Performer p,uint32_t seed){
   if(!safe||!safe->loaded||safe->clipRevision!=revision||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen performer settings.");
   const juce::ScopedLock l(safe->lock);if(safe->channels[track].committed)throw std::runtime_error("Switch the committed track to source first.");
   if(seed!=safe->ensembleSeed&&std::any_of(safe->channels.begin(),safe->channels.end(),[](auto& c){return c.committed;}))throw std::runtime_error("Switch all committed tracks to source before changing ensemble seed.");
   safe->channels[track].performer=p;safe->ensembleSeed=seed;safe->rebuildLocked();
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="Performer / Track "+juce::String(track+1);o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showOutputSettings(){
  const int track=chosenTrack,layer=selectedLayer();
  if(!loaded||layer<0||printing||captureActive.load()||loadingPlugin){setInfo("Choose a loaded instrument layer and stop recording first.");return;}
  auto& slot=instrumentSlot(channels[track],layer);if(!slot.ready||!slot.instance){setInfo("Load an instrument first.");return;}
  std::vector<std::string> buses;for(int b=0;b<8;b++){if(b<slot.instance->getBusCount(false)){auto* bus=slot.instance->getBus(false,b);int ch=slot.instance->getChannelCountOfBus(false,b);buses.push_back(bus->getName().toStdString()+" ("+std::to_string(ch)+" ch)");}else buses.push_back("Output "+std::to_string(b+1)+" (unavailable)");}
  auto safe=juce::Component::SafePointer<Player>(this);auto revision=clipRevision;auto source=channels[track].outputs[layer];
  struct OutputPanel final:juce::Component{
   std::array<juce::Label,8> labels;std::array<juce::ComboBox,8> targets;std::array<juce::Slider,8> gains,pans;std::array<juce::ToggleButton,8> polarity;juce::TextButton apply{"Apply routes"};juce::Label status;int count;std::function<void(orion::OutputRoutes)> commit;
   OutputPanel(const std::vector<std::string>& buses,const std::vector<std::string>& names,int tracks,orion::OutputRoutes cfg,std::function<void(orion::OutputRoutes)> fn):count(int(buses.size())),commit(std::move(fn)){
    for(int b=0;b<count;b++){addAndMakeVisible(labels[b]);labels[b].setText(juce::String::fromUTF8(buses[b].c_str()),juce::dontSendNotification);addAndMakeVisible(targets[b]);targets[b].addItem("Off",1);targets[b].addItem("Source track",2);for(int t=0;t<tracks;t++)targets[b].addItem("Track "+juce::String(t+1)+(t<int(names.size())?" · "+juce::String::fromUTF8(names[t].c_str()):""),t+3);targets[b].setSelectedId(cfg[b].target==-2?2:cfg[b].target==-1?1:cfg[b].target+3,juce::dontSendNotification);
     for(auto* slider:{&gains[b],&pans[b]}){addAndMakeVisible(*slider);slider->setSliderStyle(juce::Slider::LinearHorizontal);slider->setTextBoxStyle(juce::Slider::TextBoxRight,false,48,20);}gains[b].setRange(0,2,.01);gains[b].setValue(cfg[b].gain,juce::dontSendNotification);pans[b].setRange(-1,1,.01);pans[b].setValue(cfg[b].pan,juce::dontSendNotification);addAndMakeVisible(polarity[b]);polarity[b].setButtonText("Invert");polarity[b].setToggleState(cfg[b].invert,juce::dontSendNotification);}
    addAndMakeVisible(apply);addAndMakeVisible(status);status.setText("Route only outputs actually supplied by the plugin. Gain / pan / polarity.",juce::dontSendNotification);
    apply.onClick=[this]{try{auto routes=orion::defaultOutputs();for(int b=0;b<count;b++){int id=targets[b].getSelectedId();routes[b]={id==2?-2:id<=1?-1:id-3,float(gains[b].getValue()),float(pans[b].getValue()),polarity[b].getToggleState()};}commit(routes);status.setText("Routes saved; play to audition.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    setSize(900,90+count*44);
   }
   void resized()override{auto r=getLocalBounds().reduced(10);for(int b=0;b<count;b++){auto row=r.removeFromTop(44);labels[b].setBounds(row.removeFromLeft(200));targets[b].setBounds(row.removeFromLeft(240).reduced(3));gains[b].setBounds(row.removeFromLeft(160).reduced(3));pans[b].setBounds(row.removeFromLeft(160).reduced(3));polarity[b].setBounds(row);}apply.setBounds(r.removeFromTop(34).removeFromLeft(150));status.setBounds(r);}
  };
  auto panel=std::make_unique<OutputPanel>(buses,trackNames,int(session.tracks.size()),source,[safe,track,layer,revision](orion::OutputRoutes routes){if(!safe||!safe->loaded||safe->clipRevision!=revision||safe->printing||safe->loadingPlugin||safe->captureActive.load())throw std::runtime_error("Session changed; reopen outputs.");for(auto& route:routes)orion::validateOutput(route,int(safe->session.tracks.size()));const juce::ScopedLock l(safe->lock);safe->channels[track].outputs[layer]=routes;safe->rebuildLocked();});
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="Instrument microphone / auxiliary outputs";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void showLayerSettings(){
  const int track=chosenTrack,layer=selectedLayer();
  if(!loaded||layer<0||printing||captureActive.load()||loadingPlugin){setInfo("Choose an instrument layer and stop recording or printing first.");return;}
  auto revision=clipRevision;auto source=channels[track].layers[layer];auto safe=juce::Component::SafePointer<Player>(this);
  struct LayerPanel final:juce::Component {
   std::array<juce::Label,7> labels;std::array<juce::Slider,7> values;juce::ToggleButton invert{"Invert polarity"},mute{"Mute layer"};juce::TextButton apply{"Apply layer"};juce::Label status;
   std::function<void(orion::LayerSettings)> commit;
   LayerPanel(orion::LayerSettings cfg,std::function<void(orion::LayerSettings)> fn):commit(std::move(fn)){
    const char* names[]={"Lowest MIDI note","Highest MIDI note","Minimum velocity","Maximum velocity","Transpose (semitones)","Layer gain","Stereo pan"};
    const double lo[]={0,0,1,1,-48,0,-1},hi[]={127,127,127,127,48,2,1},delta[]={1,1,1,1,1,.01,.01},initial[]={double(cfg.low),double(cfg.high),double(cfg.velocityLow),double(cfg.velocityHigh),double(cfg.transpose),cfg.gain,cfg.pan};
    for(size_t k=0;k<values.size();k++){addAndMakeVisible(labels[k]);labels[k].setText(names[k],juce::dontSendNotification);addAndMakeVisible(values[k]);values[k].setSliderStyle(juce::Slider::LinearHorizontal);values[k].setTextBoxStyle(juce::Slider::TextBoxRight,false,72,24);values[k].setRange(lo[k],hi[k],delta[k]);values[k].setValue(initial[k],juce::dontSendNotification);}
    addAndMakeVisible(invert);addAndMakeVisible(mute);invert.setToggleState(cfg.invert,juce::dontSendNotification);mute.setToggleState(cfg.mute,juce::dontSendNotification);addAndMakeVisible(apply);addAndMakeVisible(status);
    status.setText("Ranges filter the original note and velocity before transposition.",juce::dontSendNotification);
    apply.onClick=[this]{try{orion::LayerSettings c;c.low=int(values[0].getValue());c.high=int(values[1].getValue());c.velocityLow=int(values[2].getValue());c.velocityHigh=int(values[3].getValue());c.transpose=int(values[4].getValue());c.gain=float(values[5].getValue());c.pan=float(values[6].getValue());c.invert=invert.getToggleState();c.mute=mute.getToggleState();orion::validateLayer(c);commit(c);status.setText("Layer settings saved. Play to audition.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    setSize(600,380);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);for(size_t k=0;k<values.size();k++){auto row=r.removeFromTop(36);labels[k].setBounds(row.removeFromLeft(190));values[k].setBounds(row.reduced(3));}auto row=r.removeFromTop(36);invert.setBounds(row.removeFromLeft(180));mute.setBounds(row.removeFromLeft(150));apply.setBounds(row.removeFromLeft(140).reduced(3));status.setBounds(r.removeFromTop(48));}
  };
  auto panel=std::make_unique<LayerPanel>(source,[safe,track,layer,revision](orion::LayerSettings cfg){
   if(!safe||!safe->loaded||safe->clipRevision!=revision||safe->printing||safe->captureActive.load()||safe->loadingPlugin)throw std::runtime_error("Session changed; reopen layer settings.");
   const juce::ScopedLock l(safe->lock);safe->channels[track].layers[layer]=cfg;safe->rebuildLocked();
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="Track "+juce::String(track+1)+" / Instrument layer "+juce::String(layer+1);o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void setProjectRecordingDirectory(const juce::File& dir){projectRecordingDirectory=dir;confirmedSaveRoot=juce::File();recoverySourceFile=juce::File();clearSessionBaseline();++recordingProjectRevision;}
 juce::File nextRecordingFile(int source){
  auto dir=projectRecordingDirectory;if(dir==juce::File())throw std::runtime_error("Save the project or use Record as...");
  auto parent=dir.getParentDirectory();auto p=fsPath(dir);
  if(!parent.isDirectory()||std::filesystem::is_symlink(p)||!dir.createDirectory().wasOk()||std::filesystem::canonical(p).parent_path()!=std::filesystem::canonical(fsPath(parent)))throw std::runtime_error("Cannot create safe project recording directory");
  return juce::File(juce::String(orion::nextTakePath(p,source).u8string()));
 }
 void requestRecording(bool manual,bool launchSequence=false){
  try{if(!audioReady())throw std::runtime_error("Approve an available audio device first.");if(captureActive.load()||printing||saveHold()||recordingChooserPending||vinylDeskOpen||vinylPending||scanActive||loadingPlugin)throw std::runtime_error("Finish active work or close the recording/archive dialogue first.");
   int source=recordSource.getSelectedId();orion::RecordInput choice;{const juce::ScopedLock l(lock);choice=orion::resolveRecordInput(source,physicalInputs,inputChannels);}if(!choice.channels)throw std::runtime_error("Choose an enabled recording source first.");if(launchSequence){const juce::ScopedLock l(lock);auto state=hardwareCaptureReady(source);if(state!=orion::HardwareCaptureStatus::Ready)throw std::runtime_error(orion::hardwareCaptureMessage(state));}
   auto revision=recordRouteRevision,projectRevision=recordingProjectRevision,deviceGeneration=recordDeviceGeneration.load();
   if(!manual&&projectRecordingDirectory!=juce::File()){beginRecording(nextRecordingFile(source),source,revision,projectRevision,deviceGeneration,launchSequence);return;}
   auto suggested=juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile(juce::String(orion::takeName(orion::takeStem(source),1)));if(projectRecordingDirectory!=juce::File())try{suggested=nextRecordingFile(source);}catch(const std::exception&){if(!manual)throw;}
   chooser=std::make_unique<juce::FileChooser>(choice.channels==1?"Save mono 24-bit WAV":"Save stereo 24-bit WAV",suggested,"*.wav");auto safe=juce::Component::SafePointer<Player>(this);
   recordingChooserPending=true;chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe,source,revision,projectRevision,deviceGeneration,launchSequence](const juce::FileChooser& f){if(!safe)return;safe->recordingChooserPending=false;if(f.getResult()!=juce::File())try{safe->beginRecording(f.getResult().withFileExtension("wav"),source,revision,projectRevision,deviceGeneration,launchSequence);}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
  }catch(const std::exception& e){setInfo(juce::String(e.what()));}
 }
 void beginRecording(const juce::File& f,int source,uint64_t routeRevision,uint64_t projectRevision,uint64_t deviceGeneration,bool launchSequence=false){
  if(scanActive||loadingPlugin||saveHold()||vinylDeskOpen||vinylPending||recallBlocked()){setInfo("Finish plugin discovery, loading, archive work or saving first.");return;}
  if(!audioReady())throw std::runtime_error("Audio device unavailable or stalled");
  if(printing){setInfo("Finish performance printing first.");return;}if(f.exists()){setInfo("Choose a new WAV filename (existing files are not overwritten).");return;}
  double sr;orion::RecordInput choice;{const juce::ScopedLock l(lock);if(!orion::recordingRequestCurrent(projectRevision,routeRevision,deviceGeneration,recordingProjectRevision,recordRouteRevision,recordDeviceGeneration.load())||source!=recordSource.getSelectedId())throw std::runtime_error("Recording source changed; choose it again.");choice=orion::resolveRecordInput(source,physicalInputs,inputChannels);if(choice.channels==0)throw std::runtime_error("Choose a currently enabled recording source.");if(passage.active||rehearsal||reviewPlaying){setInfo("Stop rehearsal, passage audition or take review before recording.");return;}if(auditionAltersSignal()){setInfo("Disable effect audition bypass and trim before recording.");return;}sr=sampleRate;if(choice.tap!=0&&currentHardwarePreflight().printOmitsExternal())throw std::runtime_error("Master and premaster do not include external hardware returns. Record and import the physical return first, or clear the live MIDI routes.");if(deferredCount()&&choice.tap!=0){setInfo("Resolve deferred plugins before recording the mix.");return;}if(writer)return;if(launchSequence){auto state=hardwareCaptureReady(source);if(state!=orion::HardwareCaptureStatus::Ready)throw std::runtime_error(orion::hardwareCaptureMessage(state));}}
  if(!orion::reserveNewTake(fsPath(f)))throw std::runtime_error("Cannot reserve a new recording file; existing files are never replaced. Retry with a new name.");
  std::unique_ptr<juce::InterProcessLock> captureLock;auto journal=prepareDirectRecordingJournal(f,sr,choice.channels,orion::directRecordingFrameLimit(choice.channels),captureLock);
  std::unique_ptr<juce::OutputStream> stream=f.createOutputStream();if(!stream||stream->getPosition()!=0){setInfo("Cannot open reserved empty WAV output.");return;}
  juce::WavAudioFormat wav;
  auto out=wav.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(sr).withNumChannels(choice.channels).withBitsPerSample(24));
  if(!out){setInfo("Cannot create 24-bit WAV writer.");return;}
  auto w=std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(out.release(),diskThread,65536);
  bool launchFailed=false;{const juce::ScopedLock l(lock);if(sampleRate!=sr||!audioReady()||!orion::recordingRequestCurrent(projectRevision,routeRevision,deviceGeneration,recordingProjectRevision,recordRouteRevision,recordDeviceGeneration.load())){setInfo("Audio device changed or interrupted; retry recording with a new filename.");return;}if(launchSequence&&hardwareCaptureReady(source)!=orion::HardwareCaptureStatus::Ready)throw std::runtime_error("Hardware capture conditions changed; choose a new filename.");writer=std::move(w);recordingWriterRate=sr;recordTap=choice.tap;recordChannelCount=choice.channels;recordPackedInput=choice.packed;recordingFile=f;directRecordingJournal=journal;directRecordingLock=std::move(captureLock);recordingFault=false;recordedFrames=0;captureActive=true;if(launchSequence&&!startLocked()){recordingFault=true;launchFailed=true;}}
  if(launchFailed){finishRecording();setInfo("Hardware playback did not start; partial WAV retained. Check MIDI and audio device.");return;}
  record.setEnabled(false);recordAs.setEnabled(false);endRecord.setEnabled(true);recordSource.setEnabled(false);setInfo("Recording "+f.getFileName()+(choice.channels==1?" (mono":" (stereo")+(launchSequence?", hardware transport launched; stop recorder separately; align WAV manually).":", no input monitoring)."));
 }
 void finishRecording(){
  std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> old;bool wasVinyl=false;uint64_t queued=0;int channels=0;double rate=0;juce::File file,journal;std::unique_ptr<juce::InterProcessLock> captureLock;
  {const juce::ScopedLock l(lock);queued=recordedFrames.load();channels=recordChannelCount;rate=recordingWriterRate;file=recordingFile;wasVinyl=vinylActive;if(wasVinyl){vinylFailed=recordingFault.load();vinylFinalFrames=recordedFrames.load();vinylActive=false;}captureActive=false;old=std::move(writer);journal=directRecordingJournal;directRecordingJournal=juce::File();captureLock=std::move(directRecordingLock);}
  if(!old)return;old.reset();bool verified=false;try{juce::WavAudioFormat format;auto stream=file.createInputStream();if(stream){std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(stream.release(),true));verified=reader&&reader->lengthInSamples>=0&&reader->bitsPerSample==24&&orion::finalizedRecordingMatches(queued,uint64_t(reader->lengthInSamples),channels,int(reader->numChannels),rate,reader->sampleRate)&&uint64_t(file.getSize())>=queued*uint64_t(channels)*3+44;}}catch(...){verified=false;}if(!verified){recordingFault=true;if(wasVinyl)vinylFailed=true;}bool journalCleanupFailed=false;if(verified&&!recordingFault.load()&&journal!=juce::File())journalCleanupFailed=!journal.deleteFile();record.setEnabled(true);recordAs.setEnabled(true);endRecord.setEnabled(false);recordSource.setEnabled(true);
  if(wasVinyl){vinylPending=true;setInfo((vinylFailed?"Vinyl capture interrupted; staging WAV retained: ":"Vinyl side staged: ")+vinylFile.getFullPathName());}else setInfo((recordingFault.load()?"Recording interrupted; WAV and recovery journal retained: ":"WAV saved: ")+recordingFile.getFullPathName());if(journalCleanupFailed)setInfo("WAV verified; completed recovery journal could not be removed: "+journal.getFullPathName());
 }
 void capture(const float* a,const float* b,int n){
  if(!writer||recordingFault.load())return;if(!orion::recordingBlockFits(recordedFrames.load(),n,recordChannelCount)||!orion::validRecordSamples(a,b,n,recordChannelCount)){recordingFault=true;return;}const float* channels[2]={a,recordChannelCount==2?b:nullptr};if(!writer->write(channels,n))recordingFault=true;else recordedFrames+=uint64_t(n);
 }
 public:
 Player(){
  setSize(1000,650);for(int g=0;g<4;g++)groups[g].settings=orion::Rack{}.groups[g];setLookAndFeel(nullptr);for(auto* b:{&open,&play,&stop,&settings,&loadPlugin,&pluginUI,&unload,&record,&recordAs,&inputDesk,&endRecord,&saveRackButton,&openRackButton,&paramSet,&paramClear,&importAudio,&editAudio,&printTake,&toggleTake,&layerEdit,&outputEdit,&performerEdit,&sidechainEdit,&masterEdit,&groupEdit,&multiPrint,&bleedEdit,&roomEdit,&tapeEdit,&micEdit,&soundEdit,&takeEdit,&sessionEdit,&hardwareEdit,&healthEdit,&salvageEdit,&assetEdit,&mixEdit,&pluginCompare,&effectCompare,&safeRackButton,&pluginInventory,&chainPreset,&timelineEdit,&clickEdit,&rehearse,&punchEdit,&compEdit,&patchEdit,&insertEdit,&transferEdit,&batchReampEdit,&batchReviewEdit,&snapshotEdit,&profileEdit,&eraDeskEdit,&methodEdit,&historicalEdit})addAndMakeVisible(*b);
  for(auto* l:{&title,&info,&pluginInfo,&recordInfo,&routeLabel,&trackLabel,&recordLabel})addAndMakeVisible(*l);
  for(auto* c:{&trackChoice,&recordSource,&slotChoice,&paramChoice})addAndMakeVisible(*c);for(auto* slider:{&fader,&panFader,&sendFader,&masterFader}){addAndMakeVisible(*slider);slider->setSliderStyle(juce::Slider::LinearHorizontal);slider->setTextBoxStyle(juce::Slider::TextBoxRight,false,60,22);}addAndMakeVisible(muteButton);addAndMakeVisible(soloButton);addAndMakeVisible(mixerInfo);addAndMakeVisible(paramHint);addAndMakeVisible(paramPoints);paramPoints.setMultiLine(true);paramPoints.setReturnKeyStartsNewLine(true);paramPoints.setTextToShowWhenEmpty("0 0.2\n16 0.8\n32 0.4",juce::Colours::grey);paramChoice.onChange=[this]{refreshParameterCurve();};paramSet.onClick=[this]{editParameterCurve(false);};paramClear.onClick=[this]{editParameterCurve(true);};
  for(size_t i=0;i<workspaceTabs.size();i++){auto& tab=workspaceTabs[i];addAndMakeVisible(tab);tab.setButtonText(orion::workspaceNames[i]);tab.setClickingTogglesState(true);tab.setRadioGroupId(719);tab.onClick=[this,i]{navigateWorkspace(orion::Workspace(i));};}workspaceTabs[size_t(workspace)].setToggleState(true,juce::dontSendNotification);addAndMakeVisible(workspaceHint);workspaceHint.setFont(juce::FontOptions(14.f));for(auto* b:{&previousWorkspace,&nextWorkspace,&studioNavigator,&contextTools,&sessionOverview,&archiveDesk,&updateDesk,&newFull,&openFull,&projectDesk,&recallReport,&checkSession,&saveFull,&saveAsFull,&chainDesk})addAndMakeVisible(*b);addAndMakeVisible(studioState);studioState.setFont(juce::FontOptions(12.f));studioState.setJustificationType(juce::Justification::topLeft);newFull.onClick=[this]{requestTransition(3);};openFull.onClick=[this]{requestTransition(4);};projectDesk.onClick=[this]{
#if ORION_EMBEDDED
 showProjectBrowser();
#endif
 };recallReport.onClick=[this]{showRecallReport();};checkSession.onClick=[this]{requestSessionCheck();};saveFull.onClick=[this]{requestFullSave();};saveAsFull.onClick=[this]{requestFullSave(0,true);};chainDesk.onClick=[this]{showTrackChain();};updateDesk.onClick=[this]{checkUpdates();};archiveDesk.onClick=[this]{showArchiveDesk();};sessionOverview.onClick=[this]{showSessionOverview();};contextTools.onClick=[this]{showContextTools();};previousWorkspace.onClick=[this]{navigateWorkspace(orion::adjacentWorkspace(studioProfile,workspace,-1));};nextWorkspace.onClick=[this]{navigateWorkspace(orion::adjacentWorkspace(studioProfile,workspace,1));};studioNavigator.onClick=[this]{showStudioNavigator();};
#if ORION_EMBEDDED
  addAndMakeVisible(expandComposer);expandComposer.onClick=[this]{compositionExpanded=expandComposer.getToggleState();layoutWorkspace();};
#endif
  title.setText("ORION / NATIVE STUDIO — development",juce::dontSendNotification);title.setFont(juce::FontOptions(22.f));info.setText("Open a Native session exported from ORION Studio.",juce::dontSendNotification);info.setJustificationType(juce::Justification::centredLeft);
  pluginInfo.setText("No plugin loaded",juce::dontSendNotification);routeLabel.setText("Plugin slot",juce::dontSendNotification);trackLabel.setText("Instrument track",juce::dontSendNotification);recordLabel.setText("Recording source",juce::dontSendNotification);
  slotChoice.addItem("Instrument layer 1",1);for(int k=0;k<3;k++)slotChoice.addItem("Instrument layer "+juce::String(k+2),10+k);for(int i=0;i<4;i++)slotChoice.addItem("Recording insert "+juce::String(i+1),6+i);slotChoice.addItem("Mix FX 1",2);slotChoice.addItem("Mix FX 2",3);for(int g=0;g<4;g++)for(int k=0;k<2;k++)slotChoice.addItem("Group "+juce::String(g+1)+" FX "+juce::String(k+1),20+g*2+k);slotChoice.addItem("Master FX 1",4);slotChoice.addItem("Master FX 2",5);slotChoice.setSelectedId(1);slotChoice.onChange=[this]{refreshMixer();};
  fader.setRange(0,1.5,.01);fader.setTextValueSuffix(" gain");panFader.setRange(-1,1,.01);panFader.setTextValueSuffix(" pan");sendFader.setRange(0,1,.01);sendFader.setTextValueSuffix(" send");masterFader.setRange(0,1,.01);masterFader.setTextValueSuffix(" master");
  for(auto* slider:{&fader,&panFader,&sendFader,&masterFader}){slider->onDragStart=[this]{const juce::ScopedLock l(lock);recordMixEdit();mixDragging=true;};slider->onDragEnd=[this]{mixDragging=false;};}
  fader.onValueChange=[this]{const juce::ScopedLock l(lock);if(!mixDragging)recordMixEdit();channels[chosenTrack].mix.gain=float(fader.getValue());};panFader.onValueChange=[this]{const juce::ScopedLock l(lock);if(!mixDragging)recordMixEdit();channels[chosenTrack].mix.pan=float(panFader.getValue());};sendFader.onValueChange=[this]{const juce::ScopedLock l(lock);if(!mixDragging)recordMixEdit();channels[chosenTrack].mix.send=float(sendFader.getValue());};masterFader.onValueChange=[this]{const juce::ScopedLock l(lock);if(!mixDragging)recordMixEdit();masterGain=float(masterFader.getValue());};muteButton.onClick=[this]{const juce::ScopedLock l(lock);recordMixEdit();channels[chosenTrack].mix.mute=muteButton.getToggleState();};soloButton.onClick=[this]{const juce::ScopedLock l(lock);recordMixEdit();channels[chosenTrack].mix.solo=soloButton.getToggleState();};
  trackChoice.setEnabled(false);recordSource.setTextWhenNothingSelected("Choose recording source");
  play.setEnabled(false);stop.setEnabled(false);pluginUI.setEnabled(false);unload.setEnabled(false);endRecord.setEnabled(false);
  #if ORION_EMBEDDED
  beginStartupRecovery();
  #endif
  juce::addDefaultFormatsToManager(formats);initializeLibrary();midiBuffer.ensureSize(65536);liveMidi.ensureSize(65536);midiInputQueue.reset(sampleRate);diskThread.startThread();readThread.startThread();
  open.setButtonText("Open render export");open.onClick=[this]{chooser=std::make_unique<juce::FileChooser>("Open ORION render session",juce::File(),"*.orion-render");auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe)return;auto file=f.getResult();if(!file.existsAsFile())return;try{std::ifstream in(file.getFullPathName().toStdString());auto s=orion::readSession(in);safe->install(std::move(s));safe->setProjectRecordingDirectory({});safe->setInfo(file.getFileName()+" loaded");}catch(const std::exception& ex){safe->setInfo(juce::String(ex.what()));}});};
  play.onClick=[this]{const juce::ScopedLock l(lock);startLocked();};rehearse.onClick=[this]{const juce::ScopedLock l(lock);try{startRehearsal();}catch(const std::exception& e){setInfo(juce::String(e.what()));}};setWantsKeyboardFocus(true);
  stop.onClick=[this]{const juce::ScopedLock l(lock);resetLocked();};
  settings.onClick=[this]{showAudioDeviceSettings();};inputDesk.onClick=[this]{showInputMeters();};
  loadPlugin.onClick=[this]{showPluginLibrary();};
  pluginUI.onClick=[this]{auto* sl=selectedSlot();if(!sl||!sl->instance)return;editorWindow.reset();auto* ed=sl->instance->createEditorIfNeeded();if(ed)editorWindow=std::make_unique<PluginWindow>(sl->instance->getName(),ed);else setInfo("This plugin provides no custom editor.");};
  unload.onClick=[this]{removePlugin();};
  trackChoice.onChange=[this]{chosenTrack=std::max(0,trackChoice.getSelectedId()-1);refreshMixer();};
  record.onClick=[this]{requestRecording(false);};recordAs.onClick=[this]{requestRecording(true);};
  saveRackButton.onClick=[this]{if(!loaded||loadingPlugin||captureActive.load()){setInfo("Open a session and stop recording or plugin loading before saving.");return;}chooser=std::make_unique<juce::FileChooser>("Save native rack (not editable composition)",juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("ORION.orion-rack"),"*.orion-rack");auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{safe->saveRack(f.getResult().withFileExtension("orion-rack"));}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});};
  openRackButton.onClick=[this]{setInfo("Only open a rack you trust: it loads local VST3 binaries. Existing rack is replaced on success.");chooser=std::make_unique<juce::FileChooser>("Open trusted native rack — loads local VST3 plugins",juce::File(),"*.orion-rack");auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe||!f.getResult().existsAsFile())return;try{safe->restoreRack(f.getResult());}catch(const std::exception& e){safe->setInfo("Rack restore failed: "+juce::String(e.what()));}});};
  importAudio.onClick=[this]{if(!loaded){setInfo("Open an arrangement and choose a mixer track first.");return;}chooser=std::make_unique<juce::FileChooser>("Import WAV onto selected mixer track",juce::File(),"*.wav");auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe||!f.getResult().existsAsFile())return;try{safe->addWave(f.getResult());}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});};
  editAudio.onClick=[this]{showClipPanel();};
  printTake.onClick=[this]{if(!loaded||printing){setInfo("Open an arrangement and finish any active print first.");return;}chooser=std::make_unique<juce::FileChooser>("Print selected performance to 24-bit WAV",juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("ORION take.wav"),"*.wav");auto safe=juce::Component::SafePointer<Player>(this);chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe||f.getResult()==juce::File())return;try{safe->beginPrint(f.getResult().withFileExtension("wav"));}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});};toggleTake.onClick=[this]{switchTake();};layerEdit.onClick=[this]{showLayerSettings();};outputEdit.onClick=[this]{showOutputSettings();};performerEdit.onClick=[this]{showPerformer();};sidechainEdit.onClick=[this]{showSidechain();};masterEdit.onClick=[this]{showControlRoom();};groupEdit.onClick=[this]{showGroups();};multiPrint.onClick=[this]{showMultitrackPrint();};bleedEdit.onClick=[this]{showBleed();};roomEdit.onClick=[this]{showRoom();};tapeEdit.onClick=[this]{showTape();};micEdit.onClick=[this]{showMicrophones();};soundEdit.onClick=[this]{showSoundcheck();};takeEdit.onClick=[this]{showTakes();};sessionEdit.onClick=[this]{showSessionLog();};hardwareEdit.onClick=[this]{showHardware();};healthEdit.onClick=[this]{showDiagnostics();};salvageEdit.onClick=[this]{showRecordingRecovery();};assetEdit.onClick=[this]{showAudioAssets();};mixEdit.onClick=[this]{showMixHistory();};pluginCompare.onClick=[this]{showPluginComparison();};effectCompare.onClick=[this]{showEffectAudition();};safeRackButton.onClick=[this]{openSafeRack();};pluginInventory.onClick=[this]{showPluginInventory();};chainPreset.onClick=[this]{showChainPresets();};timelineEdit.onClick=[this]{showAudioTimeline();};clickEdit.onClick=[this]{showMonitorClick();};punchEdit.onClick=[this]{showPunch();};compEdit.onClick=[this]{showGraphicalComp();};patchEdit.onClick=[this]{showPatchbay();};insertEdit.onClick=[this]{showInsertChain();};transferEdit.onClick=[this]{showInsertTransfer();};batchReampEdit.onClick=[this]{showBatchReamp();};batchReviewEdit.onClick=[this]{showBatchReview();};snapshotEdit.onClick=[this]{showRecordingSetups();};profileEdit.onClick=[this]{showStudioProfile();};eraDeskEdit.onClick=[this]{showEraDesk();};methodEdit.onClick=[this]{showMethodAssistant();};historicalEdit.onClick=[this]{showHistoricalEquipment();};
  endRecord.onClick=[this]{finishRecording();};initializeAudioProfile();refreshRecordInputs();refreshMixer();startTimerHz(20);
#if ORION_EMBEDDED
 setupComposer();setSize(1200,920);
#endif
 layoutWorkspace();
 }
 ~Player() override {
  if(updateTransfer)updateTransfer->cancel=true;
#if ORION_EMBEDDED
 composer.reset();
#endif
 stopTimer();if(externalIn)externalIn->stop();audioSourcePlayer.setSource(nullptr);deviceManager.removeAudioCallback(&audioSourcePlayer);deviceManager.closeAudioDevice();printing.reset();reviewReaders.clear();readAhead.clear();readThread.stopThread(5000);stopHardware();if(externalOut)externalOut->stopBackgroundThread();finishRecording();printing.reset();editorWindow.reset();eachSlot([](Slot& sl,bool){sl.instance.reset();});diskThread.stopThread(5000);if(libraryLockHeld&&!pluginRecoveryPending&&!sessionPlugins.candidates.empty())pluginSessionFile().deleteFile();
#if ORION_EMBEDDED
 endStartupRecovery();
#endif
 }
 void install(orion::Session s,std::vector<std::string> ids={},std::vector<std::string> names={},std::vector<orion::Automation> lanes={},std::vector<bool> mutes={}){
  if(loadingPlugin||scanActive||printing||captureActive.load()||saveHold()||recallBlocked()||recordingChooserPending||vinylPending||vinylDeskOpen||transitionPrompt)throw std::runtime_error("Finish active recording, archive, plugin or project work before sending another session.");
  {const juce::ScopedLock l(lock);
   bool same=loaded&&!ids.empty()&&ids==trackIds;
   bool assigned=false;for(auto& c:channels){assigned|=bool(c.synth.instance)||bool(c.synth.deferred);for(auto& sl:c.fx)assigned|=bool(sl.instance)||bool(sl.deferred);for(auto& sl:c.rec)assigned|=bool(sl.instance)||bool(sl.deferred);for(auto& sl:c.extraSynth)assigned|=bool(sl.instance)||bool(sl.deferred);}
   for(auto& g:groups)for(auto& sl:g.fx)orion::validateParameterLanes(sl.automation,s.bars*16);if(loaded&&same){if(std::any_of(channels.begin(),channels.end(),[](auto& c){return c.committed;})&&orion::sessionText(s)!=orion::sessionText(session))throw std::runtime_error("Switch committed tracks to source before changing the arrangement; printed takes remain archived.");for(size_t i=0;i<s.tracks.size();i++){auto check=[&](Slot& sl){orion::validateParameterLanes(sl.automation,s.bars*16);};check(channels[i].synth);for(auto& sl:channels[i].fx)check(sl);for(auto& sl:channels[i].rec)check(sl);for(auto& sl:channels[i].extraSynth)check(sl);}for(auto& sl:masterFx)orion::validateParameterLanes(sl.automation,s.bars*16);}else for(auto& sl:masterFx)orion::validateParameterLanes(sl.automation,s.bars*16);
   if(loaded&&!same&&!audioClips.empty())throw std::runtime_error("Remove audio clips before changing track identities; save your rack first.");if(same){orion::validateMarkers(markers,s.bars*16);orion::validateTakeTiming(clipSpecs(),session.bpm,session.bars,s.bpm,s.bars);for(auto& c:audioClips)orion::validateClip(c.spec,int(s.tracks.size()),s.bars*16,s.bpm);}
   if(loaded&&!same&&assigned)throw std::runtime_error("Track identities changed or unavailable. Unload channel plugins before opening a different arrangement; master effects can remain.");
   // Stop the previous graph before replacing session metadata. A failed reset must not mutate the arrangement.
   try{resetLocked();}catch(...){deviceGraphFault=true;throw std::runtime_error("Previous audio graph could not be reset; inspect plugins and reopen the device.");}
   rackRestoreIncomplete=true;
   try{eachSlot([](Slot& sl,bool){sl.audition={};});generationSwitch.reset();generationHistory={};generationHistoryRevision=0;generationClipRefs.clear();mixHistory.clear();mixDragging=false;if(!same){setProjectRecordingDirectory({});studioProfile={};tapeSheet={};workspace=orion::studioEra(studioProfile).home;deskSettings={};deskInitialized=false;markers.clear();++markerRevision;namedMixes.clear();ensembleSeed=1977;mastering={};room={};tape={};sessionLog={};hardware={};}++clipRevision;session=std::move(s);trackIds=std::move(ids);trackNames=std::move(names);loaded=true;masterGain=session.master;chosenTrack=std::clamp(chosenTrack,0,int(session.tracks.size())-1);
   for(size_t i=0;i<channels.size();i++){auto& c=channels[i].mix;if(!same){c=orion::ChannelMix{};channels[i].committed=false;channels[i].layers={};channels[i].performer={};channels[i].sidechains={};channels[i].group=-1;channels[i].bleed={};channels[i].placement=orion::defaultPlacement(int(i));channels[i].microphones={};channels[i].calibration={};channels[i].soundcheck.clear();channels[i].midiChannel=0;channels[i].outputs={orion::defaultOutputs(),orion::defaultOutputs(),orion::defaultOutputs(),orion::defaultOutputs()};}channels[i].automation=i<lanes.size()?std::move(lanes[i]):orion::Automation{};if(i<session.tracks.size()){c.gain=session.tracks[i].volume;c.pan=session.tracks[i].pan;if(i<mutes.size())c.mute=mutes[i];}}
   rebuildLocked();rackRestoreIncomplete=false;}catch(...){transport=false;deviceGraphFault=true;throw std::runtime_error("Native arrangement update incomplete; original audio files retained. Reopen a complete project before playing or saving.");}}
  updateTracks();play.setEnabled(true);stop.setEnabled(true);setInfo("Session loaded; choose a mixer track and plugin slot.");
 }
 // The lifecycle callbacks must not propagate third-party processor exceptions.
 void stopForDeviceFaultLocked() noexcept{
  if(writer)recordingFault=true;if(printing)printing->failed=true;
  transport=false;countIn.clear();reviewPlaying=false;
  try{resetLocked();}catch(...){deviceGraphFault=true;renderFault=true;transport=false;externalStarted=false;try{stopHardware();}catch(...){}}
 }
 void prepareToPlay(int block,double sr) override {
  routeApproved=false;++recordDeviceGeneration;deviceWatch.end();deviceGraphFault=false;
  const juce::ScopedLock l(lock);for(auto& m:rawInputMeters)m.reset();stopForDeviceFaultLocked();
  physicalInputs={{-1,-1}};inputChannels=0;
  try{
   auto* active=deviceManager.getCurrentAudioDevice();int ins=active?active->getActiveInputChannels().countNumberOfSetBits():0,outs=active?active->getActiveOutputChannels().countNumberOfSetBits():0;
   if(!orion::validDeviceFormat(sr,block,ins,outs)){deviceGraphFault=true;deviceWatch.begin(orion::deviceMillis(),sr,block,false);return;}
   sampleRate=sr;healthRate.store(sr,std::memory_order_relaxed);midiInputQueue.reset(sr);maxBlock=std::max(1,block);stems.setSize(32,maxBlock);sendBus.setSize(2,maxBlock);clipBus.setSize(2,maxBlock);layerBus.setSize(16,maxBlock);keyBus.setSize(32,maxBlock);effectBus.setSize(4,maxBlock);groupBus.setSize(8,maxBlock);premasterBus.setSize(2,maxBlock);bleedSources.setSize(32,maxBlock);bleedScratch.setSize(2,maxBlock);auditionScratch.setSize(2,maxBlock);tapeCurve.resize(size_t(maxBlock));
  auto* dev=deviceManager.getCurrentAudioDevice();physicalInputs={{-1,-1}};inputChannels=0;if(dev){auto bits=dev->getActiveInputChannels();for(int i=bits.findNextSetBit(0);i>=0&&inputChannels<2;i=bits.findNextSetBit(i+1))physicalInputs[size_t(inputChannels++)]=i;}

   eachSlot([&](Slot& sl,bool synth){if(!sl.instance)return;bool wasReady=sl.ready;sl.ready=false;try{if(wasReady)sl.instance->releaseResources();sl.ready=configurePlugin(*sl.instance,synth);if(!sl.ready)deviceGraphFault=true;}catch(...){deviceGraphFault=true;}});
   rebuildLocked();
  }catch(...){deviceGraphFault=true;}
  if(deviceGraphFault.load()){transport=false;inputChannels=0;physicalInputs={{-1,-1}};}
  deviceWatch.begin(orion::deviceMillis(),sr,block,!deviceGraphFault.load());
 }
 void releaseResources() override {
  routeApproved=false;++recordDeviceGeneration;deviceWatch.end();const juce::ScopedLock l(lock);
  for(auto& m:rawInputMeters)m.reset();stopForDeviceFaultLocked();inputChannels=0;physicalInputs={{-1,-1}};
  eachSlot([&](Slot& sl,bool){if(sl.instance&&sl.ready){sl.ready=false;try{sl.instance->releaseResources();}catch(...){deviceGraphFault=true;}}});
 }
 void getNextAudioBlock(const juce::AudioSourceChannelInfo& b) override {
  deviceWatch.beat(orion::deviceMillis());if(!audioReady()){if(captureActive.load())recordingFault=true;if(printActive.load())printDropout=true;b.clearActiveBufferRegion();return;}
  orion::CallbackTimer timer{health,b.numSamples,healthRate.load(std::memory_order_relaxed)};const juce::ScopedTryLock l(lock);
  if(!l.isLocked()){health.miss(b.numSamples);if(hardwareRunning.load())syncLost=true;if(captureActive.load())recordingFault=true;if(printActive.load())printDropout=true;b.clearActiveBufferRegion();return;}
  if(!audioReady()){if(writer)recordingFault=true;if(printing)printing->failed=true;b.clearActiveBufferRegion();return;}
  try{
  auto& buf=*b.buffer;int n=b.numSamples,offset=b.startSample;if(n<=0||n>maxBlock||offset<0||offset>buf.getNumSamples()||n>buf.getNumSamples()-offset||buf.getNumChannels()<2){countIn.clear();rehearsal=false;transport=false;if(reviewPlaying){reviewFailed=true;reviewPlaying=false;}renderFault=true;health.invalidBlocks.fetch_add(1,std::memory_order_relaxed);if(printing)printing->failed=true;if(writer)recordingFault=true;if(hardwareRunning.load())syncLost=true;b.clearActiveBufferRegion();return;}
  if(syncLost.exchange(false)){countIn.clear();rehearsal=false;transport=false;syncNotice=true;if(printing)printing->failed=true;if(writer)recordingFault=true;b.clearActiveBufferRegion();return;}
  for(int i=0;i<inputChannels&&i<2;++i)rawInputMeters[size_t(i)].add(buf.getReadPointer(i,offset),n);
  if(vinylDeskOpen&&inputChannels==2){auto v=orion::vinylLevel(buf.getReadPointer(0,offset),buf.getReadPointer(1,offset),n);vinylPeakL.store(v.left,std::memory_order_relaxed);vinylPeakR.store(v.right,std::memory_order_relaxed);if(vinylActive){if(!v.valid||recordedFrames.load()+uint64_t(n)>vinylLimit)recordingFault=true;else{auto before=recordedFrames.load();capture(buf.getReadPointer(0,offset),buf.getReadPointer(1,offset),n);if(recordedFrames.load()>before)vinylClipped.fetch_add(v.clipped,std::memory_order_relaxed);}b.clearActiveBufferRegion();return;}}
  if(vinylActive){recordingFault=true;b.clearActiveBufferRegion();return;}
  if(writer&&recordTap==0){if(recordPackedInput<0||recordPackedInput>=inputChannels||(recordChannelCount==2&&inputChannels!=2)){recordingFault=true;}else{auto* a=buf.getReadPointer(recordPackedInput,offset);auto* c=recordChannelCount==2?buf.getReadPointer(1,offset):nullptr;capture(a,c,n);}}
  b.clearActiveBufferRegion();
  float* left=buf.getWritePointer(0,offset);float* right=buf.getWritePointer(1,offset);premasterBus.clear(0,n);liveMidi.clear();midiInputQueue.removeNextBlockOfMessages(liveMidi,n);if(passage.active)liveMidi.clear();
  if(reviewPlaying&&!reviewReaders.empty()){
   for(int i=0;i<n&&reviewFrame<reviewEnd;i++,reviewFrame++){float a=0,b=0;if(!orion::reviewAverage(reviewReaders.size(),[&](size_t k,float& x,float& y){auto& reader=*reviewReaders[k];return !reader.failed.load()&&reader.cache.read(reviewFrame,x,y);},a,b)){reviewFailed=true;reviewPlaying=false;break;}double fade=std::max(1.,sampleRate*.005);float env=float(std::min({1.,double(reviewFrame-reviewFirst)/fade,double(reviewEnd-1-reviewFrame)/fade}))*reviewGain;left[i]=a*env;right[i]=b*env;}for(auto& reader:reviewReaders)reader->cache.consumeBefore(reviewFrame);if(reviewFrame>=reviewEnd)reviewPlaying=false;if(reviewFailed)b.clearActiveBufferRegion();orion::monitorMaster(left,right,n,monitorGain,monitorMono,monitorDim,monitorMute);return;
  }
  if(countIn.active){
   // Count-in is a separate monitor-only clock; arrangement sample zero is untouched.
   if(!countIn.complete()){countIn.render(left,right,n,sampleRate,session.bpm,clickSettings);orion::monitorMaster(left,right,n,monitorGain,monitorMono,monitorDim,monitorMute);return;}
   countIn.clear();liveMidi.clear();transport=true;
  }
  bool clickBlock=loaded&&transport&&!printing;auto clickFrame=automationFrame;
  if(loaded&&transport){
   orion::ProfileBlock profile(stageProfiler);if(!clipIndexValid||indexedClipRevision!=clipRevision){transport=false;renderFault=true;if(printing)printing->failed=true;if(writer)recordingFault=true;b.clearActiveBufferRegion();return;}
   if(printing&&printDropout.exchange(false))printing->failed=true;
   if(!latencyUnchanged()){if(printing)printing->failed=true;transport=false;latencyFault=true;if(writer)recordingFault=true;return;}
   profile.mark(orion::AudioStage::Setup);
   float* ls[16];float* rs[16];for(int c=0;c<16;c++){ls[c]=stems.getWritePointer(2*c);rs[c]=stems.getWritePointer(2*c+1);}
   stems.clear(0,n);sendBus.clear(0,n);groupBus.clear(0,n);if(transport)engine->processStems(ls,rs,n);
   double rateOfSteps=session.bpm/(sampleRate*15.0),autoStep=(double(automationFrame)-latencyPlan.maximum)*rateOfSteps;bool anySolo=false;for(size_t i=0;i<session.tracks.size();i++)anySolo|=channels[i].mix.solo;
   // First render and route immutable instrument outputs; only then process recording destinations.
   for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];if(c.committed||hasInstrument(c)||(printing&&printing->reamping(int(i)))){std::fill_n(ls[i],n,0.f);std::fill_n(rs[i],n,0.f);}else c.inputAlign.process(ls[i],rs[i],n);}
   for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];if(c.committed||(printing&&printing->reamping(int(i))))continue;for(int k=0;k<4;k++){auto& sl=instrumentSlot(c,k);if(!sl.ready||!sl.instance)continue;
     int count=sl.instance->getTotalNumOutputChannels();if(count<1||count>16){renderFault=true;continue;}layerBus.clear(0,n);float* ptrs[16];for(int ch=0;ch<count;ch++)ptrs[ch]=layerBus.getWritePointer(ch);juce::AudioBuffer<float> layerWork(ptrs,count,n);processSlot(sl,layerWork,&c.midi[k],n,nullptr,!printing&&k==0&&hardware.inputTrack==int(i));
     if(renderFault||!sl.plannedBuses.matches(pluginBuses(*sl.instance),true)||slotLatency(sl)!=c.plannedLayerLatency[k]){renderFault=true;transport=false;if(printing)printing->failed=true;if(writer)recordingFault=true;b.clearActiveBufferRegion();return;}
     int offset=0;for(int b=0;b<8;b++){int countBus=sl.busChannels[b];if(countBus<1)continue;int dest=orion::outputTarget(c.outputs[k][b],int(i));if((countBus==1||countBus==2)&&offset+countBus<=count&&dest>=0&&dest<int(session.tracks.size())&&!channels[dest].committed){clipBus.clear(0,n);auto* a=clipBus.getWritePointer(0);auto* bptr=clipBus.getWritePointer(1);std::copy_n(ptrs[offset],n,a);std::copy_n(ptrs[offset+(countBus==2?1:0)],n,bptr);sl.outputAlign[b].process(a,bptr,n);orion::sumOutput(c.outputs[k][b],c.layers[k],a,bptr,ls[dest],rs[dest],n);}offset+=countBus;}
   }}
   if(printing&&printing->reampData){int i=printing->reampTrack;orion::copyReampBlock(*printing->reampData,ls[i],rs[i],n,automationFrame);channels[i].inputAlign.process(ls[i],rs[i],n);}
   if(printing&&printing->batchReamp){
    for(int i=0;i<int(session.tracks.size());i++)if(auto* source=printing->reampReaders[i].get()){
     if(source->failed.load()||!orion::copyStreamReampBlock(ls[i],rs[i],n,automationFrame,printing->reampFrames,[&](uint64_t f,float& a,float& b){return source->cache.read(f,a,b);})){printing->failed=true;diskFault=true;transport=false;b.clearActiveBufferRegion();return;}
     source->cache.consumeBefore(automationFrame+uint64_t(n));channels[i].inputAlign.process(ls[i],rs[i],n);
    }
   }
    if(renderFault||(printing&&!latencyUnchanged())){if(printing)printing->failed=true;if(writer)recordingFault=true;transport=false;latencyFault=true;b.clearActiveBufferRegion();return;}
    for(size_t i=0;i<session.tracks.size();i++)captureDry(int(i),ls[i],rs[i],n);
    profile.mark(orion::AudioStage::Instruments);
    // Acoustic spill uses immutable direct signals at the aligned instrument boundary, never other microphone sums.
   for(size_t i=0;i<session.tracks.size();i++){bleedSources.copyFrom(int(2*i),0,ls[i],n);bleedSources.copyFrom(int(2*i+1),0,rs[i],n);}
   for(size_t i=0;i<session.tracks.size();i++)if(!channels[i].committed)for(size_t source=0;source<session.tracks.size();source++)if(!channels[source].committed){
    const float* a=bleedSources.getReadPointer(int(2*source)),*b=bleedSources.getReadPointer(int(2*source+1));auto* scratchL=bleedScratch.getWritePointer(0),*scratchR=bleedScratch.getWritePointer(1);
    if(source!=i)channels[i].bleedPaths[source].add(a,b,ls[i],rs[i],scratchL,scratchR,n);
    if(room.enabled)for(auto& path:channels[i].roomPaths[source])path.add(a,b,ls[i],rs[i],scratchL,scratchR,n);
   }
   profile.mark(orion::AudioStage::Acoustics);
   for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];float* ptr[2]={ls[i],rs[i]};juce::AudioBuffer<float> work(ptr,2,n);if(!c.committed){c.micStrip.process(ls[i],rs[i],n);c.soundcheck.preamp(ls[i],rs[i],n);for(int k=0;k<4;k++){processSlot(c.rec[k],work,nullptr,n);c.soundcheck.inspect(k+2,ls[i],rs[i],n);}}else work.clear();}
   if(tape.enabled){
    // Align recording strips before copying immutable tape inputs. Crosstalk never feeds back into adjacent inputs.
    for(size_t i=0;i<session.tracks.size();i++){if(!channels[i].committed)channels[i].tapeAlign.process(ls[i],rs[i],n);bleedSources.copyFrom(int(2*i),0,ls[i],n);bleedSources.copyFrom(int(2*i+1),0,rs[i],n);}
    int64_t frame=int64_t(automationFrame)-tapeBoundary-orion::tapeLatency(sampleRate);
    for(int j=0;j<n;j++)tapeCurve[size_t(j)]=orion::tapeDelay(tape,sampleRate,frame+j);
    float cross=tape.crosstalk?std::pow(10.f,tape.crosstalkDb/20):0;
    for(int i=0;i<int(session.tracks.size());i++)if(!channels[i].committed){
     if(tape.crosstalk)for(int source:{i-1,i+1})if(source>=0&&source<int(session.tracks.size())&&!channels[source].committed)orion::addTapeCrosstalk(ls[i],rs[i],bleedSources.getReadPointer(2*source),bleedSources.getReadPointer(2*source+1),n,cross);
     channels[i].tapeTrack.process(ls[i],rs[i],tapeCurve.data(),n,tape,i,frame);
    }
   }
   profile.mark(orion::AudioStage::Recording);
   if(renderFault||(printing&&!latencyUnchanged())){if(printing)printing->failed=true;if(writer)recordingFault=true;transport=false;latencyFault=true;b.clearActiveBufferRegion();return;}
   for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];if(!c.committed){c.soundcheck.inspect(6,ls[i],rs[i],n);if(printing&&c.calibration.guard&&c.soundcheck.overloaded()&&std::any_of(printing->takes.begin(),printing->takes.end(),[&](auto& t){return t.track==int(i);}))printing->failed=true;}capturePerformance(int(i),ls[i],rs[i],n);clipBus.clear(0,n);auto* cl=clipBus.getWritePointer(0);auto* cr=clipBus.getWritePointer(1);for(size_t ciIndex=0;ciIndex<clipTrackIndex.counts[i];++ciIndex){auto ci=clipTrackIndex.indices[i][ciIndex];auto& clip=audioClips[ci];if(clip.spec.take&&(!clip.spec.active||!c.committed))continue;auto window=orion::clipSampleWindow(clip.spec,sampleRate,session.bpm);if(automationFrame>=window.last||automationFrame+uint64_t(n)<=window.first)continue;if(clip.resident())clip.mix(cl,cr,n,automationFrame,sampleRate,session.bpm);else if(ci>=readAhead.size()||!readAhead[ci]||readAhead[ci]->failed.load()||!orion::mixReadAhead(clip.spec,readAhead[ci]->cache,clip.diskFrames,clip.diskRate,cl,cr,n,automationFrame,sampleRate,session.bpm)){diskUnderruns.fetch_add(1,std::memory_order_relaxed);diskFault=true;transport=false;if(printing)printing->failed=true;if(writer)recordingFault=true;b.clearActiveBufferRegion();return;}}c.clipAlign.process(cl,cr,n);for(int j=0;j<n;j++){ls[i][j]+=cl[j];rs[i][j]+=cr[j];}c.preMixAlign.process(ls[i],rs[i],n);keyBus.copyFrom(int(2*i),0,ls[i],n);keyBus.copyFrom(int(2*i+1),0,rs[i],n);}
   profile.mark(orion::AudioStage::Takes);
   for(size_t i=0;i<session.tracks.size();i++){auto& c=channels[i];float* ptr[2]={ls[i],rs[i]};juce::AudioBuffer<float> work(ptr,2,n);for(int k=0;k<2;k++)processSlot(c.fx[k],work,nullptr,n,&c.sidechains[k]);c.align.process(ls[i],rs[i],n);
    float* dl=c.group<0?left:groupBus.getWritePointer(2*c.group);float* dr=c.group<0?right:groupBus.getWritePointer(2*c.group+1);c.mix.add(ls[i],rs[i],dl,dr,sendBus.getWritePointer(0),sendBus.getWritePointer(1),n,anySolo,&c.automation,autoStep,rateOfSteps);}
   sendDelay->mix(left,right,sendBus.getReadPointer(0),sendBus.getReadPointer(1),n,.35f);
   directAlign.process(left,right,n);
   for(int g=0;g<4;g++){auto& group=groups[g];float* ptr[2]={groupBus.getWritePointer(2*g),groupBus.getWritePointer(2*g+1)};juce::AudioBuffer<float> work(ptr,2,n);for(auto& sl:group.fx)processSlot(sl,work,nullptr,n);group.align.process(ptr[0],ptr[1],n);orion::sumGroup(group.settings,ptr[0],ptr[1],left,right,n);}
   profile.mark(orion::AudioStage::Mixing);
   if(!orion::finiteStereoGain(left,right,n,mastering.input)){renderFault=true;transport=false;if(printing)printing->failed=true;if(writer)recordingFault=true;b.clearActiveBufferRegion();return;}
   orion::trimMaster(left,right,n,mastering.input,preMeter);premasterBus.copyFrom(0,0,left,n);premasterBus.copyFrom(1,0,right,n);
   float* ptr[2]={left,right};juce::AudioBuffer<float> work(ptr,2,n);for(auto& sl:masterFx)processSlot(sl,work,nullptr,n);
   auto final=mastering;final.output*=masterGain;if(!orion::finiteStereoGain(left,right,n,final.output)){renderFault=true;transport=false;if(printing)printing->failed=true;if(writer)recordingFault=true;b.clearActiveBufferRegion();return;}orion::finishMaster(left,right,n,final,postMeter);masterPeak=postMeter.peak;overload|=postMeter.clip;
   if(!latencyUnchanged()){if(printing)printing->failed=true;b.clearActiveBufferRegion();transport=false;latencyFault=true;if(writer)recordingFault=true;return;}
   if(renderFault){health.pluginFaults.fetch_add(1,std::memory_order_relaxed);transport=false;if(printing)printing->failed=true;if(writer)recordingFault=true;b.clearActiveBufferRegion();return;}
   if(passage.active){passage.gate(left,right,n,automationFrame);if(passage.completed)transport=false;}
   automationFrame+=uint64_t(n);if(automationFrame>=engine->frames()+uint64_t(latencyPlan.total())){transport=false;if(printing&&!printing->ready)printing->failed=true;}
   profile.mark(orion::AudioStage::Master);
  }

  if(writer&&recordTap>0){const float* a=recordTap==1?left:premasterBus.getReadPointer(0),*b=recordTap==1?right:premasterBus.getReadPointer(1);bool bad=false;for(int i=0;i<n;i++)if(std::abs(a[i])>1||std::abs(b[i])>1){bad=true;break;}if(bad)recordingFault=true;else capture(a,b,n);}
  if(clickBlock)orion::addMonitorClick(left,right,n,clickFrame,sampleRate,session.bpm,latencyPlan.total(),session.bars*16,clickSettings,passage.active?passage.first:0,passage.active?passage.last:UINT64_MAX);
  orion::monitorMaster(left,right,n,monitorGain,monitorMono,monitorDim,monitorMute);
  }catch(...){countIn.clear();rehearsal=false;health.pluginFaults.fetch_add(1,std::memory_order_relaxed);renderFault=true;transport=false;if(printing)printing->failed=true;if(writer)recordingFault=true;b.clearActiveBufferRegion();}
 }
 void timerCallback() override {
  if(saveRequestToken.isNotEmpty()&&juce::Time::getMillisecondCounterHiRes()-saveRequestAt>15000)cancelTransition("No response from composition editor; save not completed.");
#if ORION_EMBEDDED
  if(pendingPackage&&orion::recallTimedOut(juce::Time::getMillisecondCounterHiRes(),pendingOpenAt)){pendingPackage.reset();pendingToken.clear();pendingRecordingDirectory=juce::File();pendingSaveRoot=juce::File();pendingOpenedFile=juce::File();setEnabled(true);setInfo("Project open timed out; previous rack retained.");bridgeStatus("Project open failed: editor validation timed out; previous rack retained.");}else if(pendingApplyToken.isNotEmpty()&&orion::recallTimedOut(juce::Time::getMillisecondCounterHiRes(),pendingApplyAt))failApplyAcknowledgement();
  offerStartupRecovery();
#endif
  offerRecordingRecovery();refreshMidiPresence();refreshDeviceApproval();refreshRecordInputs();refreshSessionChanges();refreshStudioState();
  if(updateTransfer&&!updateTransfer->cancel.load())updateDesk.setButtonText("Cancel "+juce::String(int(100*updateTransfer->received.load()/std::max<uint64_t>(1,updateTransfer->total)))+"%");
  if(deviceWatch.poll(orion::deviceMillis())){if(captureActive.load())recordingFault=true;if(printActive.load())printDropout=true;}
  if(deviceWatch.notice.load()){const juce::ScopedTryLock l(lock);if(l.isLocked()&&deviceWatch.notice.exchange(false)){++recordDeviceGeneration;stopForDeviceFaultLocked();setInfo(deviceGraphFault.load()?"Audio graph preparation failed. Partial recordings retained; inspect plugins and reopen audio device.":"Audio device stopped, changed or stalled. Partial recordings retained; recheck device and restart manually.");}}
  finishPrint();serviceHardware();servicePassage();{const juce::ScopedTryLock l(lock);if(l.isLocked()&&!reviewReaders.empty()&&!reviewPlaying){reviewReaders.clear();playingReductionPreview.reset();setInfo(reviewFailed?"Take review stopped: WAV read failure.":"Take review finished.");}}
  {const juce::ScopedTryLock l(lock);if(l.isLocked()){if(diskFault){setInfo("Disk playback underrun or WAV read failure; playback stopped. Check storage and restart.");}else if(renderFault&&!renderNotice){renderNotice=true;setInfo("Audio processing fault. Playback stopped; inspect plugins and diagnostics.");}else if(syncNotice){syncNotice=false;setInfo("Hardware synchronization interrupted by an audio dropout. Playback stopped; restart from the beginning.");}}}
  bool running=false,rec=false,counting=false;double countRemaining=0;double printPercent=-1;int printCount=0;double sr=48000;float peak=0,mp=0,pre=0,prms=0,postrms=0;bool clipped=false;int compensated=0;bool reportFault=false;{const juce::ScopedTryLock l(lock);if(l.isLocked()){if(rawMeterResetPending){for(auto& m:rawInputMeters)m.reset();rawMeterResetPending=false;}rawMeterPhysical=physicalInputs;for(int i=0;i<2;++i)rawMeterDisplay[size_t(i)]=rawInputMeters[size_t(i)].drain();rawMeterDisplayAt=orion::deviceMillis();running=transport;counting=countIn.active;countRemaining=countIn.active?double(countIn.total-countIn.frame)/sampleRate:0;rec=bool(writer);if(printing){printCount=int(printing->takes.size());printPercent=100;for(auto& t:printing->takes){printPercent=std::min(printPercent,100.0*t.written/t.total);if(t.dry)printPercent=std::min(printPercent,100.0*t.dryProgress.written/t.dryProgress.total);}}sr=sampleRate;peak=std::max(channels[chosenTrack].mix.peakL,channels[chosenTrack].mix.peakR);mp=masterPeak;pre=preMeter.peak;prms=preMeter.rms;postrms=postMeter.rms;clipped=overload;compensated=latencyPlan.total();if(latencyFault&&!latencyNotice){latencyNotice=true;reportFault=true;}}}
  if(reportFault)setInfo("Plugin latency or channel layout changed. Playback stopped; inspect routing and press Play to recalculate alignment.");
  mixerInfo.setText("Channel peak "+juce::String(20*std::log10(std::max(.000001f,peak)),1)+" dBFS | Pre "+juce::String(20*std::log10(std::max(.000001f,pre)),1)+" | Post "+juce::String(20*std::log10(std::max(.000001f,mp)),1)+(clipped?" OVER":"")+" | RMS "+juce::String(20*std::log10(std::max(.000001f,prms)),1)+"/"+juce::String(20*std::log10(std::max(.000001f,postrms)),1)+" | PDC "+juce::String(compensated*1000.0/sr,1)+" ms",juce::dontSendNotification);play.setButtonText(counting?"Count-in":running?"Playing":"Play");rehearse.setButtonText(counting?"Count-in "+juce::String(countRemaining,1)+" s":juce::String("Rehearse / count-in"));if(rec&&recordingFault.load()){finishRecording();return;}recordInfo.setText(counting?"Count-in · "+juce::String(countRemaining,1)+" s":printPercent>=0?"Printing "+juce::String(printCount)+" tracks · "+juce::String(printPercent,1)+"%":rec?"Recording · "+juce::String(double(recordedFrames.load())/sr,1)+(recordChannelCount==1?" s · mono":" s · stereo"):(projectRecordingDirectory==juce::File()?juce::String("Recorder idle · choose destination"):juce::String("Recorder idle · ")+projectRecordingDirectory.getFullPathName()),juce::dontSendNotification);
 }
 bool keyPressed(const juce::KeyPress& key)override{
  // Only unhandled native keystrokes; embedded composition and plugin editors retain their own shortcuts.
  auto* focus=juce::Component::getCurrentlyFocusedComponent();if(dynamic_cast<juce::TextEditor*>(focus)||dynamic_cast<juce::ComboBox*>(focus))return false;
  if(key.getModifiers().isAnyModifierKeyDown())return false;
  if(key.getKeyCode()==juce::KeyPress::F5Key){rehearse.triggerClick();return true;}
  if(key.getKeyCode()==juce::KeyPress::F6Key){if(play.isEnabled())play.triggerClick();return true;}
  if(key.getKeyCode()==juce::KeyPress::F7Key){stop.triggerClick();return true;}
  return false;
 }
 void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(0xff181e1c));}
 orion::StudioContext currentStudioContext(){
  orion::StudioContext c;c.workspace=workspace;c.loaded=loaded;c.slot=slotChoice.getSelectedId();
  const juce::ScopedLock l(lock);c.busy=transport||countIn.active||reviewPlaying||bool(printing)||captureActive.load()||loadingPlugin||scanActive||saveHold()||recordingChooserPending||vinylDeskOpen||vinylPending;
  if(loaded&&chosenTrack>=0&&chosenTrack<int(session.tracks.size())){
   c.committed=channels[chosenTrack].committed;
   for(auto& clip:audioClips)if(clip.spec.take&&clip.spec.track==chosenTrack){c.hasTakes=true;c.linked|=!clip.spec.batch.empty();}
   if(auto* slot=selectedSlot()){c.ready=slot->ready&&bool(slot->instance);c.deferred=bool(slot->deferred);}
  }return c;
 }
 bool archiveIdle(){const juce::ScopedLock l(lock);return !transport&&!countIn.active&&!reviewPlaying&&!printing&&!captureActive.load()&&!loadingPlugin&&!scanActive&&!saveHold()&&!recordingChooserPending;}
 struct ArchiveEntry{juce::File folder;orion::ArchiveOriginal original;};
 static orion::ArchiveOriginal readOriginalManifest(const juce::File& folder){
  auto file=folder.getChildFile("Original.orion-archive");if(std::filesystem::is_symlink(fsPath(folder))||std::filesystem::is_symlink(fsPath(file))||!file.existsAsFile()||file.getSize()>int64_t(orion::archiveManifestLimit))throw std::runtime_error("Missing or unsafe original manifest");
  juce::MemoryBlock data;if(!file.loadFileAsData(data)||data.getSize()>orion::archiveManifestLimit)throw std::runtime_error("Cannot read original manifest");return orion::readArchiveOriginal(std::string(static_cast<const char*>(data.getData()),data.getSize()));
 }
 static std::unique_ptr<juce::AudioFormatReader> archiveWaveReader(const juce::File& file){
  juce::WavAudioFormat fmt;auto input=file.createInputStream();if(!input)throw std::runtime_error("Cannot read source WAV");std::unique_ptr<juce::AudioFormatReader> reader(fmt.createReaderFor(input.release(),true));
  if(!reader||reader->usesFloatingPointData||!std::isfinite(reader->sampleRate)||reader->sampleRate<8000||reader->sampleRate>384000||reader->sampleRate!=std::floor(reader->sampleRate)||reader->numChannels<1||reader->numChannels>2||(reader->bitsPerSample!=16&&reader->bitsPerSample!=24&&reader->bitsPerSample!=32)||reader->lengthInSamples<=0)throw std::runtime_error("Choose mono or stereo integer PCM WAV, 16/24/32 bit");
  return reader;
 }
 static void verifyOriginalFormat(const juce::File& file,const orion::ArchiveOriginal& a){
  auto reader=archiveWaveReader(file);if(reader->sampleRate!=a.rate||reader->numChannels!=a.channels||reader->bitsPerSample!=a.bits||uint64_t(reader->lengthInSamples)!=a.frames)throw std::runtime_error("Archived WAV metadata differs");
 }
 void importArchiveOriginal(const juce::File& root,const juce::File& source,const std::string& title={},const std::string& origin={},const std::string& captureReport={}){
  if(!archiveIdle())throw std::runtime_error("Stop recording and playback before archive copying");
  if(!root.isDirectory()||std::filesystem::is_symlink(fsPath(root)))throw std::runtime_error("Unsafe archive directory");
  if(!source.existsAsFile()||source.getSize()<12||uint64_t(source.getSize())>orion::folderAssetLimit)throw std::runtime_error("WAV must be at most 1 GiB");
  auto reader=archiveWaveReader(source);orion::ArchiveOriginal a;a.title=title.empty()?source.getFileNameWithoutExtension().toStdString():title;a.source=origin.empty()?source.getFileName().toStdString():origin;a.date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();a.rate=uint32_t(reader->sampleRate);a.channels=reader->numChannels;a.bits=reader->bitsPerSample;a.frames=uint64_t(reader->lengthInSamples);reader.reset();
  auto key=orion::inspectWave(fsPath(source));a.asset=key.name();orion::validateArchiveOriginal(a);
  auto free=root.getBytesFreeOnVolume();if(free>=0&&uint64_t(free)<key.bytes+8192)throw std::runtime_error("Insufficient space for original WAV");
  auto dir=root.getChildFile("Original "+juce::Uuid().toString());if(dir.exists()||!dir.createDirectory().wasOk())throw std::runtime_error("Cannot create original archive entry");
  try{
   auto target=dir.getChildFile(juce::String(a.asset));{std::ifstream in(fsPath(source),std::ios::binary);std::ofstream out(fsPath(target),std::ios::binary|std::ios::trunc);if(!in||!out)throw std::runtime_error("Cannot copy original");auto copied=orion::fingerprintWave(in,&out);out.close();if(!out||copied.name()!=a.asset)throw std::runtime_error("Source changed during copy");}
   orion::verifyArchiveOriginal(fsPath(dir),a);verifyOriginalFormat(target,a);if(!orion::equalAssets(fsPath(source),fsPath(target)))throw std::runtime_error("Original copy is not byte-identical");
   if(!captureReport.empty()&&!dir.getChildFile("Vinyl.orion-capture").replaceWithData(captureReport.data(),captureReport.size()))throw std::runtime_error("Cannot save vinyl capture report");
   auto manifest=dir.getChildFile("Original.orion-archive");auto bytes=orion::writeArchiveOriginal(a);juce::TemporaryFile temp(manifest);if(!temp.getFile().replaceWithData(bytes.data(),bytes.size())||manifest.exists()||!temp.overwriteTargetFileWithTemporary())throw std::runtime_error("Cannot finalize original manifest");
  }catch(...){dir.deleteRecursively();throw;}
 }
 void beginVinyl(const juce::File& root,const std::string& title){
  if(scanActive)throw std::runtime_error("Finish plugin discovery first");
  if(!audioReady())throw std::runtime_error("Audio device unavailable or stalled");
  if(vinylPending||vinylActive||!archiveIdle())throw std::runtime_error("Finish the previous capture or stop studio transport");
  if(title.empty()||title.size()>900||std::any_of(title.begin(),title.end(),[](unsigned char c){return c<32||c==127;}))throw std::runtime_error("Enter a valid album / side title");
  if(!root.isDirectory()||std::filesystem::is_symlink(fsPath(root)))throw std::runtime_error("Unsafe archive root");
  auto* dev=deviceManager.getCurrentAudioDevice();if(!dev||!dev->isOpen()||dev->getActiveInputChannels().countNumberOfSetBits()!=2)throw std::runtime_error("Enable exactly two audio inputs in Audio device settings");
  auto rate=dev->getCurrentSampleRate();if(!orion::vinylRate(rate))throw std::runtime_error("Select a device sample rate from 44.1 to 192 kHz");
  auto bits=dev->getActiveInputChannels();auto names=dev->getInputChannelNames();auto left=bits.findNextSetBit(0),right=bits.findNextSetBit(left+1);
  if(left<0||right<0||right>=names.size())throw std::runtime_error("Cannot identify stereo input pair");
  std::string device=(dev->getName()+" / L: "+names[left]+" / R: "+names[right]).toStdString();
  auto free=root.getBytesFreeOnVolume();if(free>=0&&free<64*1024*1024)throw std::runtime_error("Insufficient disk space");
  auto limit=free<0?orion::vinylFrameLimit:std::min(orion::vinylFrameLimit,uint64_t(free-32*1024*1024)/12);
  auto stage=root.getChildFile(".Vinyl staging "+juce::Uuid().toString());if(stage.exists()||!stage.createDirectory().wasOk())throw std::runtime_error("Cannot create capture staging");
  auto file=stage.getChildFile("Capture.wav");
  std::unique_ptr<juce::InterProcessLock> captureLock;juce::File journal;
  try{
   if(!orion::reserveNewTake(fsPath(file)))throw std::runtime_error("Cannot reserve vinyl capture WAV");journal=prepareDirectRecordingJournal(file,rate,2,limit,captureLock);
   std::unique_ptr<juce::OutputStream> stream=file.createOutputStream();if(!stream)throw std::runtime_error("Cannot create capture WAV");
   juce::WavAudioFormat wav;auto out=wav.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));if(!out)throw std::runtime_error("Cannot create 24-bit PCM writer");
   auto w=std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(out.release(),diskThread,65536);
   {const juce::ScopedLock l(lock);if(writer||transport||inputChannels!=2||sampleRate!=rate)throw std::runtime_error("Audio device or transport changed; retry");
    vinylRoot=root;vinylFile=file;vinylTitle=title;vinylDevice=device;vinylSampleRate=uint32_t(rate);vinylLimit=limit;vinylMarkers.clear();vinylFinalFrames=0;vinylClipped=0;vinylFailed=false;recordingFile=file;directRecordingJournal=journal;directRecordingLock=std::move(captureLock);recordingWriterRate=rate;recordTap=0;recordChannelCount=2;recordPackedInput=0;recordedFrames=0;recordingFault=false;writer=std::move(w);vinylActive=true;captureActive=true;}
   record.setEnabled(false);recordAs.setEnabled(false);endRecord.setEnabled(true);recordSource.setEnabled(false);
  }catch(...){if(journal==juce::File())stage.deleteRecursively();throw;}
 }
 void commitVinyl(){
  if(vinylActive||!vinylPending||vinylFailed||!archiveIdle())throw std::runtime_error("No completed uninterrupted capture available");
  auto reader=archiveWaveReader(vinylFile);auto frames=vinylFinalFrames;if(reader->sampleRate!=vinylSampleRate||reader->numChannels!=2||reader->bitsPerSample!=24||uint64_t(reader->lengthInSamples)!=frames)throw std::runtime_error("Capture WAV length or format does not match recorder; staging retained");reader.reset();
  auto markers=vinylMarkers;if(!markers.empty()&&markers.back()==frames)markers.pop_back();
  auto report=orion::vinylReport(vinylSampleRate,frames,vinylClipped.load(),markers,vinylDevice);
  importArchiveOriginal(vinylRoot,vinylFile,vinylTitle,"Vinyl / unprocessed stereo line capture",report);
  vinylPending=false;setInfo("Vinyl original copied and verified. Staging WAV retained as an extra copy: "+vinylFile.getFullPathName());
 }
 void showVinylDesk(juce::File root){
  if(vinylDeskOpen)return;auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component,private juce::Timer{
   juce::TextEditor title;juce::Label help,device,meter,status,notice;juce::TextButton settings{"Audio device"},start{"Record side"},stop{"Stop / stage"},mark{"Track marker"},archive{"Verify and archive"},keep{"Keep WAV / reset"},reveal{"Show staging"};
   juce::Component::SafePointer<Player> player;juce::File root;
   Panel(juce::Component::SafePointer<Player> p,juce::File r):player(p),root(std::move(r)){
    for(auto* c:std::array<juce::Component*,13>{&title,&help,&device,&meter,&status,&notice,&settings,&start,&stop,&mark,&archive,&keep,&reveal})addAndMakeVisible(*c);
    title.setTextToShowWhenEmpty("Album / Side A or B",juce::Colours::grey);help.setText("Use wired LINE output or a phono preamp, two line inputs, phantom power off. Adjust interface gain; aim for peaks around -12 to -6 dBFS. No software input monitoring or processing.",juce::dontSendNotification);help.setJustificationType(juce::Justification::topLeft);
    settings.onClick=[this]{if(player&&!player->vinylActive)player->settings.triggerClick();};
    start.onClick=[this]{action([&]{player->beginVinyl(root,title.getText().trim().toStdString());});};
    stop.onClick=[this]{action([&]{if(player->vinylActive)player->finishRecording();});};
    mark.onClick=[this]{action([&]{if(!player->vinylActive)return;auto f=player->recordedFrames.load();auto& m=player->vinylMarkers;if(f&&m.size()<99&&(m.empty()||f>m.back()))m.push_back(f);});};
    archive.onClick=[this]{action([&]{player->commitVinyl();notice.setText("Original archived and verified; refresh catalogue.",juce::dontSendNotification);});};
    keep.onClick=[this]{action([&]{if(!player->vinylActive){player->vinylPending=false;notice.setText("Staged WAV retained, not added to archive.",juce::dontSendNotification);}});};
    reveal.onClick=[this]{if(player&&player->vinylFile.existsAsFile())player->vinylFile.revealToUser();};setSize(820,365);startTimerHz(10);timerCallback();
   }
   ~Panel()override{stopTimer();if(player){if(player->vinylActive)player->finishRecording();const juce::ScopedLock l(player->lock);player->vinylDeskOpen=false;}}
   void action(std::function<void()> f){if(!player)return;notice.setText("",juce::dontSendNotification);try{f();timerCallback();}catch(const std::exception& e){notice.setText(juce::String(e.what()),juce::dontSendNotification);}}
   void timerCallback()override{
    if(!player)return;bool active=player->vinylActive,pending=player->vinylPending;auto* dev=player->deviceManager.getCurrentAudioDevice();auto inputs=dev?dev->getActiveInputChannels().countNumberOfSetBits():0;
    juce::String pair;if(dev){auto b=dev->getActiveInputChannels();auto names=dev->getInputChannelNames();auto l=b.findNextSetBit(0),r=b.findNextSetBit(l+1);if(inputs==2&&l>=0&&r>=0&&r<names.size())pair=" / "+names[l]+" (L), "+names[r]+" (R)";}
    device.setText(dev?dev->getName()+" / "+juce::String(dev->getCurrentSampleRate(),0)+" Hz / "+juce::String(inputs)+" inputs"+pair:juce::String("No audio device"),juce::dontSendNotification);
    auto db=[](float p){return juce::String(20*std::log10(std::max(0.000001f,p)),1);};
    meter.setText(inputs==2?"L "+db(player->vinylPeakL.load())+" dBFS | R "+db(player->vinylPeakR.load())+" dBFS | "+juce::String(juce::int64(player->vinylClipped.load()))+" near-full-scale frames":juce::String("Enable stereo inputs for level monitoring"),juce::dontSendNotification);
    start.setEnabled(!active&&!pending&&inputs==2);title.setEnabled(!active&&!pending);settings.setEnabled(!active);stop.setEnabled(active);mark.setEnabled(active&&player->vinylMarkers.size()<99);archive.setEnabled(pending&&!player->vinylFailed);keep.setEnabled(pending);reveal.setEnabled(!active&&player->vinylFile.existsAsFile());
    if(active||pending)status.setText((active?"Recording: ":player->vinylFailed?"Interrupted / WAV retained: ":"Staged: ")+juce::String(player->vinylTitle)+" / "+juce::String(double(active?player->recordedFrames.load():player->vinylFinalFrames)/std::max(1u,player->vinylSampleRate),1)+" s / "+juce::String(int(player->vinylMarkers.size()))+" markers"+(player->vinylClipped.load()?" / CHECK CLIPPING":""),juce::dontSendNotification);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);help.setBounds(r.removeFromTop(52));device.setBounds(r.removeFromTop(32));title.setBounds(r.removeFromTop(36));meter.setBounds(r.removeFromTop(40));notice.setBounds(r.removeFromBottom(32));status.setBounds(r.removeFromBottom(36));auto a=r.removeFromTop(38);int n=4;for(auto* b:{&settings,&start,&stop,&mark})b->setBounds(a.removeFromLeft(a.getWidth()/n--).reduced(2));a=r.removeFromTop(38);n=3;for(auto* b:{&archive,&keep,&reveal})b->setBounds(a.removeFromLeft(a.getWidth()/n--).reduced(2));}
  };
  {const juce::ScopedLock l(lock);vinylDeskOpen=true;vinylPeakL=0;vinylPeakR=0;}
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(new Panel(safe,root));o.dialogTitle="ORION / Vinyl capture";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showArchiveInspection(const ArchiveEntry& entry){
  if(!archiveIdle()||vinylDeskOpen)throw std::runtime_error("Stop transport and close vinyl desk first");
  auto path=orion::verifyArchiveOriginal(fsPath(entry.folder),entry.original);juce::File file{juce::String(path.u8string())};verifyOriginalFormat(file,entry.original);
  auto safe=juce::Component::SafePointer<Player>(this);auto token=++archiveReviewSerial;auto a=entry.original;
  auto play=[safe,entry,a,token](uint64_t first,uint64_t last){
   if(!safe||first>=last||last>a.frames)throw std::runtime_error("Invalid archive playback range");
   {const juce::ScopedLock l(safe->lock);if(safe->archiveReviewToken==token)safe->resetLocked();}
   if(!safe->archiveIdle()||safe->vinylDeskOpen)throw std::runtime_error("Stop other transport first");
   if(!safe->audioReady()||!safe->deviceManager.getCurrentAudioDevice()||safe->sampleRate!=a.rate)throw std::runtime_error("Set audio device to original sample rate before playback");
   auto p=orion::verifyArchiveOriginal(fsPath(entry.folder),a);auto reader=archiveWaveReader(juce::File(juce::String(p.u8string())));
   if(reader->sampleRate!=a.rate||reader->bitsPerSample!=a.bits||reader->numChannels!=a.channels||uint64_t(reader->lengthInSamples)!=a.frames)throw std::runtime_error("Original format changed");
   orion::ClipSpec spec;spec.offset=std::nextafter(double(first)/a.rate,0.);spec.length=double(last-first)/a.rate;
   auto staged=std::make_unique<WaveReadAhead>(safe->readThread,std::move(reader),spec);
   const juce::ScopedLock l(safe->lock);if(safe->sampleRate!=a.rate||safe->transport||safe->printing||safe->captureActive.load())throw std::runtime_error("Transport or device changed");
   safe->resetLocked();safe->reviewReaders.push_back(std::move(staged));safe->reviewFirst=safe->reviewFrame=first;safe->reviewEnd=last;safe->reviewGain=1.f;safe->archiveReviewToken=token;safe->reviewPlaying=true;
  };
  auto stop=[safe,token]{if(safe){const juce::ScopedLock l(safe->lock);if(safe->archiveReviewToken==token)safe->resetLocked();}};
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(new orion::ArchiveInspectionPanel(file,a,play,stop));o.dialogTitle="ORION / Original audio inspection";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showArchiveRestoration(const ArchiveEntry& entry,const juce::File& root){
  if(!archiveIdle()||vinylDeskOpen)throw std::runtime_error("Stop transport and close vinyl desk first");
  auto a=entry.original;orion::verifyArchiveOriginal(fsPath(entry.folder),a);auto safe=juce::Component::SafePointer<Player>(this);auto token=++archiveReviewSerial;
  auto play=[safe,a,token](const juce::File& folder,const std::string& asset,uint32_t bits,uint64_t first,uint64_t last,float gain){
   if(!safe||first>=last||last>a.frames||!std::isfinite(gain)||gain<0||gain>1)throw std::runtime_error("Invalid audition range");{const juce::ScopedLock l(safe->lock);if(safe->archiveReviewToken==token)safe->resetLocked();}
   if(!safe->archiveIdle()||safe->vinylDeskOpen||!safe->audioReady()||!safe->deviceManager.getCurrentAudioDevice()||safe->sampleRate!=a.rate)throw std::runtime_error("Stop other transport and match device sample rate");
   auto p=orion::resolveManagedAsset(fsPath(folder),asset);auto reader=archiveWaveReader(juce::File(juce::String(p.u8string())));if(reader->sampleRate!=a.rate||reader->bitsPerSample!=bits||reader->numChannels!=a.channels||uint64_t(reader->lengthInSamples)!=a.frames)throw std::runtime_error("Audition WAV metadata mismatch");
   orion::ClipSpec spec;spec.offset=std::nextafter(double(first)/a.rate,0.);spec.length=double(last-first)/a.rate;auto staged=std::make_unique<WaveReadAhead>(safe->readThread,std::move(reader),spec);
   const juce::ScopedLock l(safe->lock);if(safe->sampleRate!=a.rate||safe->transport||safe->printing||safe->captureActive.load())throw std::runtime_error("Transport or device changed");safe->resetLocked();safe->reviewReaders.push_back(std::move(staged));safe->reviewFirst=safe->reviewFrame=first;safe->reviewEnd=last;safe->reviewGain=gain;safe->archiveReviewToken=token;safe->reviewPlaying=true;
  };
  auto stop=[safe,token]{if(safe){const juce::ScopedLock l(safe->lock);if(safe->archiveReviewToken==token)safe->resetLocked();}};
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(new orion::ArchiveRestorationPanel(root,entry.folder,a,play,stop));o.dialogTitle="ORION / Non-destructive restoration";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showArchiveEditions(const ArchiveEntry& entry,const juce::File& root){
  if(!archiveIdle()||vinylDeskOpen)throw std::runtime_error("Stop transport and close vinyl desk first");
  auto a=entry.original;orion::verifyArchiveOriginal(fsPath(entry.folder),a);auto safe=juce::Component::SafePointer<Player>(this);auto token=++archiveReviewSerial;
  auto play=[safe,a,token](const juce::File& folder,const std::string& asset,uint32_t bits,uint64_t first,uint64_t last,float gain){
   if(!safe||first>=last||last>a.frames||!std::isfinite(gain)||gain<0||gain>1)throw std::runtime_error("Invalid audition range");{const juce::ScopedLock l(safe->lock);if(safe->archiveReviewToken==token)safe->resetLocked();}
   if(!safe->archiveIdle()||safe->vinylDeskOpen||!safe->audioReady()||!safe->deviceManager.getCurrentAudioDevice()||safe->sampleRate!=a.rate)throw std::runtime_error("Stop other transport and match device sample rate");
   auto p=orion::resolveManagedAsset(fsPath(folder),asset);auto reader=archiveWaveReader(juce::File(juce::String(p.u8string())));if(reader->sampleRate!=a.rate||reader->bitsPerSample!=bits||reader->numChannels!=a.channels||uint64_t(reader->lengthInSamples)!=a.frames)throw std::runtime_error("Audition WAV metadata mismatch");
   orion::ClipSpec spec;spec.offset=std::nextafter(double(first)/a.rate,0.);spec.length=double(last-first)/a.rate;auto staged=std::make_unique<WaveReadAhead>(safe->readThread,std::move(reader),spec);
   const juce::ScopedLock l(safe->lock);if(safe->sampleRate!=a.rate||safe->transport||safe->printing||safe->captureActive.load())throw std::runtime_error("Transport or device changed");safe->resetLocked();safe->reviewReaders.push_back(std::move(staged));safe->reviewFirst=safe->reviewFrame=first;safe->reviewEnd=last;safe->reviewGain=gain;safe->archiveReviewToken=token;safe->reviewPlaying=true;
  };
  auto stop=[safe,token]{if(safe){const juce::ScopedLock l(safe->lock);if(safe->archiveReviewToken==token)safe->resetLocked();}};
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(new orion::ArchiveEditionsPanel(root,entry.folder,a,play,stop));o.dialogTitle="ORION / External restoration and mastering editions";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showArchiveAlbum(const ArchiveEntry& entry,const juce::File& root){
  if(!archiveIdle()||vinylDeskOpen)throw std::runtime_error("Stop transport and close vinyl desk first");orion::verifyArchiveOriginal(fsPath(entry.folder),entry.original);
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(new orion::ArchiveAlbumPanel(root,entry.folder,entry.original));o.dialogTitle="ORION / Album production";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showArchiveCatalogue(juce::File root){
  auto safe=juce::Component::SafePointer<Player>(this);
  struct Panel final:juce::Component{
   juce::Label heading,status;juce::ComboBox choice;juce::TextEditor details;juce::TextButton add{"Import original WAV"},verify{"Verify original"},refresh{"Refresh catalogue"},reveal{"Show entry folder"},cd{"Extract audio CD"},vinyl{"Record vinyl"},inspect{"Inspect / play"},restore{"Restore"},editions{"Editions"},album{"Album"},assembly{"Assemble / audit"};
   std::vector<ArchiveEntry> entries;std::function<void(Panel&)> reload;std::function<void(juce::Component::SafePointer<Panel>)> importer;std::function<void(const ArchiveEntry&)> check;
   Panel(juce::String path,std::function<void(Panel&)> r,std::function<void(juce::Component::SafePointer<Panel>)> i,std::function<void(const ArchiveEntry&)> v):reload(std::move(r)),importer(std::move(i)),check(std::move(v)){
    for(auto* c:std::array<juce::Component*,15>{&heading,&status,&choice,&details,&add,&verify,&refresh,&reveal,&cd,&vinyl,&inspect,&restore,&editions,&album,&assembly})addAndMakeVisible(*c);heading.setText(path,juce::dontSendNotification);details.setMultiLine(true);details.setReadOnly(true);details.setScrollbarsShown(true);choice.onChange=[this]{describe();};
    refresh.onClick=[this]{reload(*this);};add.onClick=[this]{importer(juce::Component::SafePointer<Panel>(this));};verify.onClick=[this]{try{auto n=choice.getSelectedId()-1;if(n<0||size_t(n)>=entries.size())return;check(entries[size_t(n)]);status.setText("Original fingerprint and WAV format verified.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};reveal.onClick=[this]{auto n=choice.getSelectedId()-1;if(n>=0&&size_t(n)<entries.size())entries[size_t(n)].folder.revealToUser();};setSize(850,460);reload(*this);
   }
   void describe(){auto n=choice.getSelectedId()-1;bool valid=n>=0&&size_t(n)<entries.size();verify.setEnabled(valid);reveal.setEnabled(valid);inspect.setEnabled(valid);restore.setEnabled(valid);editions.setEnabled(valid);album.setEnabled(valid);if(!valid){details.setText("No original selected.",false);return;}auto& a=entries[size_t(n)].original;
    details.setText("ORIGINAL / protected from editing by ORION\n"+juce::String(a.title)+"\nSource: "+juce::String(a.source)+"\nImported: "+juce::String(a.date)+"\n"+juce::String(int(a.rate))+" Hz / "+juce::String(int(a.bits))+" bit / "+juce::String(int(a.channels))+" channel(s)\n"+juce::String(double(a.frames)/a.rate,2)+" seconds\nFingerprint: "+juce::String(a.asset)+"\n\nVerification is explicit. No restoration or gain changes are applied.",false);
   }
   void resized()override{auto r=getLocalBounds().reduced(12);heading.setBounds(r.removeFromTop(36));choice.setBounds(r.removeFromTop(36).reduced(2));status.setBounds(r.removeFromBottom(40));auto row=r.removeFromBottom(38);auto row2=r.removeFromBottom(38);int m=5;for(auto* b:{&inspect,&restore,&editions,&album,&assembly})b->setBounds(row2.removeFromLeft(row2.getWidth()/m--).reduced(2));int n=6;for(auto* b:{&add,&verify,&refresh,&reveal,&cd,&vinyl})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));details.setBounds(r.reduced(2));}
  };
  auto panel=std::make_unique<Panel>(root.getFullPathName(),[root](Panel& p){try{
   p.entries.clear();p.choice.clear(juce::dontSendNotification);size_t invalid=0,seen=0;bool capped=false;
   auto loadEntry=[&](const std::filesystem::directory_entry& entry){if(!entry.is_directory()||entry.is_symlink()||entry.path().filename().u8string().rfind("Original ",0)!=0)return;if(p.entries.size()>=orion::archiveCatalogueLimit){capped=true;return;}try{juce::File folder{juce::String(entry.path().u8string())};p.entries.push_back({folder,readOriginalManifest(folder)});}catch(...){++invalid;}};
    for(auto& entry:std::filesystem::directory_iterator(fsPath(root))){if(++seen>4096||capped){capped=true;break;}if(!entry.is_directory()||entry.is_symlink())continue;if(entry.path().filename().u8string().rfind("CD Album ",0)==0){for(auto& child:std::filesystem::directory_iterator(entry.path())){if(++seen>4096||capped){capped=true;break;}loadEntry(child);}}else loadEntry(entry);}
   std::sort(p.entries.begin(),p.entries.end(),[](auto& a,auto& b){return a.original.date>b.original.date;});for(size_t i=0;i<p.entries.size();i++)p.choice.addItem(juce::String(p.entries[i].original.title)+" / "+juce::String(p.entries[i].original.date),int(i+1));if(!p.entries.empty())p.choice.setSelectedId(1,juce::dontSendNotification);p.describe();p.status.setText(juce::String(int(p.entries.size()))+" entries / "+juce::String(int(invalid))+" unreadable manifests"+(capped?" / catalogue limit reached":""),juce::dontSendNotification);
  }catch(const std::exception& e){p.status.setText(juce::String(e.what()),juce::dontSendNotification);}},[safe,root](juce::Component::SafePointer<Panel> p){if(!safe||!p)return;if(!safe->archiveIdle()){p->status.setText("Stop transport before importing.",juce::dontSendNotification);return;}
   safe->chooser=std::make_unique<juce::FileChooser>("Choose original PCM WAV",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"*.wav");safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,root,p](const juce::FileChooser& f){if(!safe||!p||!f.getResult().existsAsFile())return;try{safe->importArchiveOriginal(root,f.getResult());p->reload(*p);p->status.setText("Byte-identical original copied and verified.",juce::dontSendNotification);}catch(const std::exception& e){p->status.setText(juce::String(e.what()),juce::dontSendNotification);}});
  },[safe](const ArchiveEntry& e){if(!safe||!safe->archiveIdle())throw std::runtime_error("Stop transport before verification");auto path=orion::verifyArchiveOriginal(fsPath(e.folder),e.original);verifyOriginalFormat(juce::File(juce::String(path.u8string())),e.original);});
  auto panelSafe=juce::Component::SafePointer<Panel>(panel.get());panel->inspect.onClick=[safe,panelSafe]{if(!safe||!panelSafe)return;try{int n=panelSafe->choice.getSelectedId()-1;if(n>=0&&size_t(n)<panelSafe->entries.size())safe->showArchiveInspection(panelSafe->entries[size_t(n)]);}catch(const std::exception& e){panelSafe->status.setText(juce::String(e.what()),juce::dontSendNotification);}};
  panel->restore.onClick=[safe,panelSafe,root]{if(!safe||!panelSafe)return;try{int n=panelSafe->choice.getSelectedId()-1;if(n>=0&&size_t(n)<panelSafe->entries.size())safe->showArchiveRestoration(panelSafe->entries[size_t(n)],root);}catch(const std::exception& e){panelSafe->status.setText(juce::String(e.what()),juce::dontSendNotification);}};
  panel->editions.onClick=[safe,panelSafe,root]{if(!safe||!panelSafe)return;try{int n=panelSafe->choice.getSelectedId()-1;if(n>=0&&size_t(n)<panelSafe->entries.size())safe->showArchiveEditions(panelSafe->entries[size_t(n)],root);}catch(const std::exception& e){panelSafe->status.setText(juce::String(e.what()),juce::dontSendNotification);}};
  panel->album.onClick=[safe,panelSafe,root]{if(!safe||!panelSafe)return;try{int n=panelSafe->choice.getSelectedId()-1;if(n>=0&&size_t(n)<panelSafe->entries.size())safe->showArchiveAlbum(panelSafe->entries[size_t(n)],root);}catch(const std::exception& e){panelSafe->status.setText(juce::String(e.what()),juce::dontSendNotification);}};
  panel->assembly.onClick=[safe,panelSafe,root]{if(!safe||!panelSafe||!safe->archiveIdle())return;try{std::vector<std::pair<juce::File,orion::ArchiveOriginal>> items;for(auto& e:panelSafe->entries)items.push_back({e.folder,e.original});juce::DialogWindow::LaunchOptions o;o.content.setOwned(new orion::ArchiveAssemblyPanel(root,std::move(items)));o.dialogTitle="ORION / Album assembly and integrity";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();}catch(const std::exception& e){panelSafe->status.setText(juce::String(e.what()),juce::dontSendNotification);}};
  panel->vinyl.onClick=[safe,root]{if(safe&&safe->archiveIdle())safe->showVinylDesk(root);};
  #if JUCE_USE_CDREADER && JUCE_WINDOWS
   panel->cd.onClick=[safe,root]{if(!safe||!safe->archiveIdle())return;juce::DialogWindow::LaunchOptions cdOptions;cdOptions.content.setOwned(new orion::CdArchivePanel(root,[safe]{return safe&&safe->archiveIdle();}));cdOptions.dialogTitle="ORION / Audio CD extraction";cdOptions.dialogBackgroundColour=juce::Colour(0xff181e1c);cdOptions.escapeKeyTriggersCloseButton=true;cdOptions.useNativeTitleBar=true;cdOptions.resizable=true;cdOptions.launchAsync();};
#else
   panel->cd.setEnabled(false);panel->cd.setTooltip("Native CD extraction currently targets Windows.");
#endif
   juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION Archive & Restoration / Originals";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showArchiveDesk(){
  if(!archiveIdle()){setInfo("Stop transport before opening Archive & Restoration.");return;}auto safe=juce::Component::SafePointer<Player>(this);chooser=std::make_unique<juce::FileChooser>("Choose parent directory for ORION Archive",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"");chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe](const juce::FileChooser& f){if(!safe||!f.getResult().isDirectory())return;try{if(!safe->archiveIdle())throw std::runtime_error("Stop transport first");auto root=f.getResult();if(root.getFileName()!="ORION Archive")root=root.getChildFile("ORION Archive");if(std::filesystem::is_symlink(fsPath(root))||!root.createDirectory().wasOk())throw std::runtime_error("Cannot create safe archive folder");safe->showArchiveCatalogue(root);}catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}});
 }
 void showSessionOverview(){
  auto safe=juce::Component::SafePointer<Player>(this);
  struct Snapshot{juce::String header,report;bool loaded=false,busy=false;};
  struct Panel final:juce::Component,private juce::Timer{
   juce::Label header,status;juce::TextEditor report;std::array<juce::TextButton,9> tools;std::function<std::optional<Snapshot>()> read;std::function<void(int)> action;
   Panel(std::function<std::optional<Snapshot>()> rd,std::function<void(int)> go):read(std::move(rd)),action(std::move(go)){
    addAndMakeVisible(header);addAndMakeVisible(status);addAndMakeVisible(report);header.setFont(juce::FontOptions(17.f));report.setMultiLine(true);report.setReadOnly(true);report.setScrollbarsShown(true);
    const char* labels[]={"Recording preflight","Recording console","Audio timeline","Mixing workspace","Mastering workspace","Plugin inventory","Session log","Diagnostics","Generation history"};
    for(size_t i=0;i<tools.size();i++){auto& b=tools[i];addAndMakeVisible(b);b.setButtonText(labels[i]);b.onClick=[this,i]{try{action(int(i));status.setText("Opened selected tool.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};}
    status.setText("Read-only overview. Capture requires separate arming and validation.",juce::dontSendNotification);setSize(880,640);timerCallback();startTimerHz(2);
   }
   void timerCallback()override{try{auto v=read();if(!v)return;header.setText(v->header,juce::dontSendNotification);if(report.getText()!=v->report)report.setText(v->report,false);
    for(size_t i=0;i<tools.size();i++)tools[i].setEnabled(i==7||(v->loaded&&!v->busy));
   }catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);for(auto& b:tools)b.setEnabled(false);stopTimer();}}
   void resized()override{auto r=getLocalBounds().reduced(12);header.setBounds(r.removeFromTop(38));status.setBounds(r.removeFromBottom(32));for(int i=2;i>=0;i--){auto row=r.removeFromBottom(38);for(int k=0;k<3;k++)tools[size_t(i*3+k)].setBounds(row.removeFromLeft(row.getWidth()/(3-k)).reduced(2));}report.setBounds(r.reduced(2));}
  };
  auto panel=std::make_unique<Panel>([safe]()->std::optional<Snapshot>{
   if(!safe)throw std::runtime_error("Studio closed");const juce::ScopedTryLock l(safe->lock);if(!l.isLocked())return std::nullopt;Snapshot v;orion::SessionReadiness state;state.loaded=safe->loaded;state.busy=safe->transport||safe->countIn.active||safe->reviewPlaying||bool(safe->printing)||safe->captureActive.load()||safe->loadingPlugin;v.loaded=state.loaded;v.busy=state.busy;state.device=safe->deviceManager.getCurrentAudioDevice()!=nullptr;
   v.header=state.busy?"Studio active / status only":state.loaded?"Session overview / transport idle":"Session overview / no arrangement";juce::String text;
   if(state.loaded){state.channels=safe->session.tracks.size();state.seconds=safe->session.bars*16*15./safe->session.bpm;state.deferred=size_t(safe->deferredCount());state.audition=safe->auditionAltersSignal();size_t ready=0;safe->eachSlot([&](Slot& sl,bool){if(sl.instance){if(sl.ready)++ready;else ++state.unavailable;}});
    size_t takeCount=0,dry=0,active=0,ordinary=0;for(auto& c:safe->audioClips){if(c.spec.take){++takeCount;active+=c.spec.active;dry+=!c.spec.dryPath.empty();}else ++ordinary;}
    for(size_t i=0;i<state.channels;i++)state.committed+=safe->channels[i].committed;
    text<<orion::studioEra(safe->studioProfile).name<<" / "<<orion::productionTechnique(safe->studioProfile).name<<"\n"<<juce::String(safe->session.bpm,1)<<" BPM | "<<safe->session.bars<<" bars | "<<juce::String(state.seconds,1)<<" s\n";
    text<<"Audio device: "<<(state.device?"configured":"not configured")<<" | "<<juce::String(safe->sampleRate,0)<<" Hz / "<<safe->maxBlock<<" samples\n";
    text<<"Channels: "<<int(state.channels)<<" | Live: "<<int(state.channels-state.committed)<<" | Committed: "<<int(state.committed)<<"\n";
    text<<"Takes: "<<int(takeCount)<<" | Active flags: "<<int(active)<<" | Dry references: "<<int(dry)<<" | Other clips: "<<int(ordinary)<<"\n";
    text<<"Plugins: "<<int(ready)<<" ready / "<<int(state.deferred)<<" deferred / "<<int(state.unavailable)<<" unavailable\n";
    text<<"Room: "<<(safe->room.enabled?"on":"off")<<" | Tape: "<<(safe->tape.enabled?"on":"off")<<" | Generation snapshots: "<<int(safe->generationHistory.nodes.size())<<" (recall checked separately)\n\n";
   }
   auto blockers=orion::recordingBlockers(state);text<<"RECORDING READINESS\n";if(blockers.empty())text<<"No general blockers detected. Arm sources and run recording console checks.\n";else for(auto& b:blockers)text<<"- "<<juce::String(b)<<"\n";
   if(state.loaded){text<<"\nCHANNEL OVERVIEW\n";for(size_t i=0;i<state.channels;i++){size_t n=0;for(auto& c:safe->audioClips)if(c.spec.take&&c.spec.track==int(i))++n;text<<int(i+1)<<" / "<<(i<safe->trackNames.size()?juce::String(safe->trackNames[i]):juce::String("Channel"))<<" | "<<(safe->channels[i].committed?"COMMITTED":"LIVE")<<" | "<<int(n)<<" take(s)\n";}}
   v.report=text;return v;
  },[safe](int id){if(!safe)throw std::runtime_error("Studio closed");if(id==7){safe->showDiagnostics();return;}if(!safe->mixEditable())throw std::runtime_error("Open a session and finish recording first");{const juce::ScopedLock l(safe->lock);if(safe->transport||safe->countIn.active||safe->reviewPlaying)throw std::runtime_error("Stop transport before opening this tool");}
   switch(id){case 0:safe->showRecordingPreflight();break;case 1:safe->showMultitrackPrint();break;case 2:safe->showAudioTimeline();break;case 3:safe->navigateWorkspace(orion::Workspace::Mixing);break;case 4:safe->navigateWorkspace(orion::Workspace::Mastering);break;case 5:safe->showPluginInventory();break;case 6:safe->showSessionLog();break;case 8:safe->showGenerationHistory();break;default:throw std::runtime_error("Unknown overview action");}
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION session overview";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;o.launchAsync();
 }
 void showContextTools(){
  auto context=currentStudioContext();auto actions=orion::studioActions(context);auto rev=clipRevision,pr=pluginRevision;auto track=chosenTrack;auto ws=workspace;auto slot=context.slot;auto safe=juce::Component::SafePointer<Player>(this);
  juce::PopupMenu menu;menu.addSectionHeader(context.loaded?(context.committed?"Committed channel / ":"Live channel / ")+juce::String(orion::workspaceGuides[size_t(ws)].purpose):juce::String("No session loaded"));
  if(context.busy)menu.addSectionHeader("Stop transport before editing equipment or takes");
  for(size_t i=0;i<actions.size();i++)menu.addItem(int(i+1),orion::studioActionName(actions[i]));
  menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&contextTools),[safe,actions,rev,pr,track,ws,slot](int choice){
   if(!safe||choice<1||size_t(choice)>actions.size())return;try{
    if(safe->clipRevision!=rev||safe->pluginRevision!=pr||safe->chosenTrack!=track||safe->workspace!=ws||safe->slotChoice.getSelectedId()!=slot)throw std::runtime_error("Selection changed; reopen context tools");
    auto action=actions[size_t(choice-1)];auto now=orion::studioActions(safe->currentStudioContext());if(std::find(now.begin(),now.end(),action)==now.end())throw std::runtime_error("Tool no longer available; stop transport or reopen menu");
    using A=orion::StudioAction;switch(action){
     case A::OpenSession:safe->requestTransition(4);break;case A::Diagnostics:safe->showDiagnostics();break;case A::Library:safe->showPluginLibrary();break;case A::PluginEditor:safe->pluginUI.triggerClick();break;case A::Inventory:safe->showPluginInventory();break;case A::Layers:safe->showLayerSettings();break;case A::Outputs:safe->showOutputSettings();break;case A::Soundcheck:safe->showSoundcheck();break;case A::Preflight:safe->showRecordingPreflight();break;case A::RecordConsole:safe->showMultitrackPrint();break;case A::Takes:safe->showTakes();break;case A::Timeline:safe->showAudioTimeline();break;case A::Comp:safe->showGraphicalComp();break;case A::BatchReview:safe->showBatchReview();break;case A::InsertChain:safe->showInsertChain();break;case A::EffectAudition:safe->showEffectAudition();break;case A::Sidechain:safe->showSidechain();break;case A::Groups:safe->showGroups();break;case A::ControlRoom:safe->showControlRoom();break;case A::MixHistory:safe->showMixHistory();break;case A::Patchbay:safe->showPatchbay();break;case A::PluginComparison:safe->showPluginComparison();break;
    }
   }catch(const std::exception& e){safe->setInfo(juce::String(e.what()));}
  });
 }
 void navigateWorkspace(orion::Workspace destination){
  orion::workspacePosition(studioProfile,destination);workspace=destination;compositionExpanded=false;expandComposer.setToggleState(false,juce::dontSendNotification);layoutWorkspace();
 }
 void showStudioNavigator(){
  auto safe=juce::Component::SafePointer<Player>(this);auto profile=studioProfile;
  struct Panel final:juce::Component{
   juce::Label header,context,status;std::array<juce::TextButton,7> stages;std::array<juce::Label,7> descriptions;juce::TextButton composition{"Composition editor"},preflight{"Recording preflight"},history{"Generation history"},compare{"Compare productions"},patch{"Patchbay"},timeline{"Audio timeline"};
   Panel(orion::StudioProfile p,orion::Workspace selected,juce::String current,bool embedded,std::function<void(int)> go){
    auto& era=orion::studioEra(p);for(auto* c:std::array<juce::Component*,9>{&header,&context,&status,&composition,&preflight,&history,&compare,&patch,&timeline})addAndMakeVisible(*c);
    header.setFont(juce::FontOptions(18.f));header.setText("Studio navigator / "+juce::String(era.name),juce::dontSendNotification);context.setText(current+" | "+juce::String(orion::productionTechnique(p).name),juce::dontSendNotification);status.setText("Navigation only. No recording, plugin or project changes are applied.",juce::dontSendNotification);
    auto run=[this,go](int id){try{go(id);status.setText("Opened selected workspace or tool.",juce::dontSendNotification);}catch(const std::exception& e){status.setText(juce::String(e.what()),juce::dontSendNotification);}};
    for(size_t i=0;i<era.order.size();i++){auto w=era.order[i];auto index=size_t(w);auto& b=stages[i];addAndMakeVisible(b);addAndMakeVisible(descriptions[i]);b.setButtonText(juce::String(int(i+1))+" / "+era.tabs[index]);b.setClickingTogglesState(true);b.setRadioGroupId(933);b.setToggleState(w==selected,juce::dontSendNotification);b.onClick=[run,index]{run(int(index));};descriptions[i].setText(orion::workspaceGuides[index].nextTask,juce::dontSendNotification);}
    composition.setEnabled(embedded);composition.onClick=[run]{run(7);};preflight.onClick=[run]{run(8);};history.onClick=[run]{run(9);};compare.onClick=[run]{run(10);};patch.onClick=[run]{run(11);};timeline.onClick=[run]{run(12);};setSize(940,495);
   }
   void resized()override{auto r=getLocalBounds().reduced(14);header.setBounds(r.removeFromTop(38));context.setBounds(r.removeFromTop(32));for(size_t i=0;i<stages.size();i++){auto row=r.removeFromTop(40);stages[i].setBounds(row.removeFromLeft(220).reduced(2));descriptions[i].setBounds(row.reduced(3));}auto row=r.removeFromTop(40);composition.setBounds(row.removeFromLeft(row.getWidth()/3).reduced(2));preflight.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));timeline.setBounds(row.reduced(2));row=r.removeFromTop(40);history.setBounds(row.removeFromLeft(row.getWidth()/3).reduced(2));compare.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));patch.setBounds(row.reduced(2));status.setBounds(r);}
  };
  int committed=0;if(loaded)for(size_t i=0;i<session.tracks.size();i++)committed+=channels[i].committed;
  auto context=loaded?juce::String(int(session.tracks.size()))+" channels / "+juce::String(committed)+" committed / "+juce::String(int(audioClips.size()))+" clips":juce::String("No native session loaded");
  bool embedded=false;
#if ORION_EMBEDDED
  embedded=bool(composer);
#endif
  auto panel=std::make_unique<Panel>(profile,workspace,context,embedded,[safe,profile](int id){
   if(!safe||safe->studioProfile.era!=profile.era||safe->studioProfile.technique!=profile.technique)throw std::runtime_error("Studio profile changed; reopen navigator");
   if(id>=0&&id<7){safe->navigateWorkspace(orion::Workspace(id));return;}
   if(id==7){
#if ORION_EMBEDDED
    if(safe->composer){safe->compositionExpanded=true;safe->expandComposer.setToggleState(true,juce::dontSendNotification);safe->layoutWorkspace();return;}
#endif
    throw std::runtime_error("Composition editor requires the integrated desktop build");
   }
   if(!safe->mixEditable())throw std::runtime_error("Open a session and finish recording before opening this tool");
   switch(id){case 8:safe->showRecordingPreflight();break;case 9:safe->showGenerationHistory();break;case 10:safe->showProductionComparison();break;case 11:safe->showPatchbay();break;case 12:safe->showAudioTimeline();break;default:throw std::runtime_error("Invalid navigation action");}
  });
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(panel.release());o.dialogTitle="ORION studio navigator";o.dialogBackgroundColour=juce::Colour(0xff181e1c);o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
 }
 void layoutWorkspace(){
  auto r=getLocalBounds().reduced(12);
#if ORION_EMBEDDED
  if(composer){auto layout=orion::workspaceLayout(r.getHeight(),true,compositionExpanded);composer->setBounds(r.removeFromTop(layout.composerHeight));}
#endif
  // Every workspace owns a small group of existing controls. Never hide transport,
  // recording stop, selected track/slot, or status feedback.
  for(auto* b:{&open,&settings,&loadPlugin,&pluginUI,&unload,&record,&recordAs,&inputDesk,&saveRackButton,&openRackButton,&paramSet,&paramClear,&importAudio,&editAudio,&printTake,&toggleTake,&layerEdit,&outputEdit,&performerEdit,&sidechainEdit,&masterEdit,&groupEdit,&multiPrint,&bleedEdit,&roomEdit,&tapeEdit,&micEdit,&soundEdit,&takeEdit,&sessionEdit,&hardwareEdit,&healthEdit,&salvageEdit,&assetEdit,&mixEdit,&pluginCompare,&effectCompare,&safeRackButton,&pluginInventory,&chainPreset,&timelineEdit,&clickEdit,&rehearse,&punchEdit,&compEdit,&patchEdit,&insertEdit,&transferEdit,&batchReampEdit,&batchReviewEdit,&snapshotEdit,&profileEdit,&eraDeskEdit,&methodEdit,&historicalEdit})b->setVisible(false);
  for(auto* c:std::array<juce::Component*,11>{&recordLabel,&recordSource,&fader,&panFader,&sendFader,&masterFader,&muteButton,&soloButton,&paramChoice,&paramHint,&paramPoints})c->setVisible(false);
  auto row=r.removeFromTop(32);title.setBounds(row.removeFromLeft(std::min(380,row.getWidth()/2)));
#if ORION_EMBEDDED
  expandComposer.setBounds(row.removeFromRight(178));
#endif
  auto place=[&](juce::Rectangle<int> area,std::initializer_list<juce::Component*> components){int remaining=int(components.size());for(auto* c:components){auto cell=area.removeFromLeft(remaining>0?area.getWidth()/remaining:0);c->setBounds(cell.reduced(3,2));c->setVisible(true);--remaining;}};
  place(row,{&play,&stop,&endRecord});
  auto tabs=r.removeFromTop(34);auto& era=orion::studioEra(studioProfile);for(size_t i=0;i<era.order.size();i++){auto index=size_t(era.order[i]);auto& tab=workspaceTabs[index];tab.setButtonText(era.tabs[index]);tab.setBounds(tabs.removeFromLeft(tabs.getWidth()/int(era.order.size()-i)).reduced(2));tab.setToggleState(index==size_t(workspace),juce::dontSendNotification);}
  info.setBounds(r.removeFromTop(38));recordInfo.setBounds(r.removeFromTop(24));mixerInfo.setBounds(r.removeFromTop(25));
  row=r.removeFromTop(34);trackLabel.setBounds(row.removeFromLeft(56));trackChoice.setBounds(row.removeFromLeft(row.getWidth()/3).reduced(2));routeLabel.setBounds(row.removeFromLeft(68));slotChoice.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));pluginInfo.setBounds(row.reduced(2));
  workspaceHint.setVisible(!compositionExpanded);for(auto* b:{&previousWorkspace,&nextWorkspace,&studioNavigator,&contextTools,&sessionOverview})b->setVisible(!compositionExpanded);archiveDesk.setVisible(false);updateDesk.setVisible(false);for(auto* b:{&newFull,&openFull,&projectDesk,&recallReport,&checkSession,&saveFull,&saveAsFull,&chainDesk})b->setVisible(false);studioState.setVisible(!compositionExpanded);
  if(compositionExpanded)return;
  studioState.setBounds(r.removeFromTop(40));
  auto buttons=[&](std::initializer_list<juce::Component*> components){place(r.removeFromTop(36),components);};
  const char* hints[]={"Project and session tools · device, recovery and diagnostics","Instrument layers · routing and performance preparation","Recording chain · F5 rehearse / F6 play / F7 stop","Audio inventory · takes, comping and recovery","Balance and routing · automation and processing","Master gain staging · monitoring and processing","Plugin library · presets, inventory and comparison"};
  workspaceHint.setText(juce::String(hints[size_t(workspace)])+" | "+juce::String(orion::productionTechnique(studioProfile).name),juce::dontSendNotification);auto navigation=r.removeFromTop(30);auto position=orion::workspacePosition(studioProfile,workspace);nextWorkspace.setBounds(navigation.removeFromRight(80).reduced(2));previousWorkspace.setBounds(navigation.removeFromRight(85).reduced(2));studioNavigator.setBounds(navigation.removeFromRight(145).reduced(2));contextTools.setBounds(navigation.removeFromRight(106).reduced(2));sessionOverview.setBounds(navigation.removeFromRight(88).reduced(2));previousWorkspace.setEnabled(position>0);nextWorkspace.setEnabled(position+1<era.order.size());workspaceHint.setText(juce::String(int(position+1))+"/7  "+orion::workspaceGuides[size_t(workspace)].purpose+" | "+orion::productionTechnique(studioProfile).name,juce::dontSendNotification);workspaceHint.setBounds(navigation.reduced(2));
  switch(workspace){
   case orion::Workspace::Session:
#if ORION_EMBEDDED
   buttons({&newFull,&projectDesk,&openFull,&saveFull,&saveAsFull,&checkSession});buttons({&settings,&hardwareEdit,&chainDesk,&archiveDesk,&updateDesk});buttons({&open,&saveRackButton,&openRackButton,&safeRackButton,&recallReport});
#else
   buttons({&open,&settings,&hardwareEdit,&chainDesk,&saveRackButton,&openRackButton});buttons({&safeRackButton,&archiveDesk,&updateDesk});
#endif
   buttons({&sessionEdit,&healthEdit,&profileEdit,&eraDeskEdit,&methodEdit,&historicalEdit});break;
   case orion::Workspace::Sources:buttons({&chainDesk,&loadPlugin,&pluginUI,&unload,&chainPreset});buttons({&layerEdit,&outputEdit,&performerEdit,&pluginInventory});break;
   case orion::Workspace::Recording:{
    using E=orion::StudioEra;
    switch(studioProfile.era){
     case E::Mono:buttons({&eraDeskEdit,&methodEdit,&historicalEdit,&roomEdit,&micEdit,&bleedEdit,&soundEdit,&rehearse});buttons({&multiPrint,&printTake,&toggleTake,&tapeEdit});buttons({&loadPlugin,&pluginUI,&effectCompare,&chainPreset,&snapshotEdit});break;
     case E::EarlyMultitrack:buttons({&eraDeskEdit,&methodEdit,&historicalEdit,&tapeEdit,&multiPrint,&printTake,&toggleTake});buttons({&roomEdit,&micEdit,&bleedEdit,&soundEdit,&rehearse});buttons({&loadPlugin,&pluginUI,&effectCompare,&chainPreset,&snapshotEdit});break;
     case E::Analogue1970s:buttons({&eraDeskEdit,&methodEdit,&historicalEdit,&roomEdit,&micEdit,&bleedEdit,&soundEdit,&tapeEdit});buttons({&loadPlugin,&pluginUI,&effectCompare,&chainPreset,&snapshotEdit});buttons({&printTake,&multiPrint,&toggleTake,&rehearse});break;
     case E::Hybrid1980s:buttons({&eraDeskEdit,&methodEdit,&historicalEdit,&loadPlugin,&pluginUI,&tapeEdit,&rehearse});buttons({&soundEdit,&multiPrint,&printTake,&toggleTake,&snapshotEdit});buttons({&roomEdit,&micEdit,&bleedEdit,&effectCompare,&chainPreset});break;
     case E::Digital1990s:buttons({&eraDeskEdit,&methodEdit,&historicalEdit,&multiPrint,&printTake,&toggleTake,&soundEdit});buttons({&snapshotEdit,&loadPlugin,&pluginUI,&effectCompare,&chainPreset});buttons({&roomEdit,&micEdit,&bleedEdit,&tapeEdit,&rehearse});break;
     case E::Modern:buttons({&eraDeskEdit,&methodEdit,&historicalEdit,&multiPrint,&rehearse,&printTake,&toggleTake});buttons({&loadPlugin,&pluginUI,&effectCompare,&chainPreset,&snapshotEdit});buttons({&soundEdit,&roomEdit,&micEdit,&bleedEdit,&tapeEdit});break;
    }auto captureRow=r.removeFromTop(36);place(captureRow.removeFromLeft(captureRow.getWidth()*45/100),{&recordSource});place(captureRow,{&record,&recordAs,&inputDesk,&clickEdit});buttons({&settings,&hardwareEdit});break;}
   case orion::Workspace::Takes:buttons({&timelineEdit,&takeEdit,&assetEdit,&importAudio,&editAudio,&batchReviewEdit});buttons({&toggleTake,&salvageEdit,&multiPrint,&punchEdit,&compEdit,&batchReampEdit});break;
   case orion::Workspace::Mixing:buttons({&fader,&panFader,&sendFader,&muteButton,&soloButton});buttons({&groupEdit,&sidechainEdit,&mixEdit,&loadPlugin,&pluginUI});buttons({&paramChoice,&paramSet,&paramClear});paramHint.setBounds(r.removeFromTop(22));paramHint.setVisible(true);paramPoints.setBounds(r.removeFromTop(48).reduced(3));paramPoints.setVisible(true);break;
   case orion::Workspace::Mastering:buttons({&masterFader,&masterEdit,&mixEdit});buttons({&loadPlugin,&pluginUI,&pluginCompare,&effectCompare,&chainPreset});{auto captureRow=r.removeFromTop(36);place(captureRow.removeFromLeft(captureRow.getWidth()*45/100),{&recordSource});place(captureRow,{&record,&recordAs,&inputDesk});}break;
   case orion::Workspace::Equipment:buttons({&loadPlugin,&pluginUI,&unload,&pluginInventory});buttons({&pluginCompare,&effectCompare,&chainPreset,&patchEdit,&insertEdit,&transferEdit});break;
  }
 }
 void resized() override {layoutWorkspace();}

};
class App final:public juce::JUCEApplication {
 struct Window:juce::DocumentWindow {Window():DocumentWindow(ORION_WINDOW_NAME ORION_RELEASE_VERSION,juce::Colour(0xff181e1c),allButtons){setUsingNativeTitleBar(true);setContentOwned(new Player(),true);setResizable(true,true);setResizeLimits(820,500,2560,1800);
#if ORION_EMBEDDED
 setResizeLimits(820,680,2560,1800);
#endif
 centreWithSize(getWidth(),getHeight());setVisible(true);}void closeButtonPressed()override{juce::JUCEApplication::getInstance()->systemRequestedQuit();}};
 std::unique_ptr<Window> window;
 public:const juce::String getApplicationName()override{return ORION_TEST_PROFILE?ORION_PROFILE_NAME:"ORION Native Preview";}const juce::String getApplicationVersion()override{return ORION_RELEASE_VERSION;}void initialise(const juce::String&)override{auto args=getCommandLineParameterArray();if(!args.isEmpty()&&args[0]=="--orion-vst3-scan-worker"){setApplicationReturnValue(orion::runScannerWorker(args));quit();return;}window=std::make_unique<Window>();}void systemRequestedQuit()override{if(window)if(auto* player=dynamic_cast<Player*>(window->getContentComponent())){player->requestTransition(1);return;}quit();}void shutdown()override{window.reset();if(installerAfterShutdown){auto ready=*installerAfterShutdown;installerAfterShutdown.reset();try{orion::verifyDownloadedInstaller(ready);if(!ready.file.startAsProcess())throw std::runtime_error("Could not launch verified setup");}catch(const std::exception& e){ready.file.getSiblingFile("Update-error.txt").replaceWithText(juce::String(e.what()));}}}
};
START_JUCE_APPLICATION(App)
