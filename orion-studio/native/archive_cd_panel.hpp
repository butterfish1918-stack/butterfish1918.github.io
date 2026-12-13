#pragma once
#include "archive_cd.hpp"
#include <thread>
#include <atomic>
#include <mutex>
#if JUCE_USE_CDREADER && JUCE_WINDOWS
namespace orion {
class CdArchivePanel final:public juce::Component,private juce::Timer {
 juce::ComboBox drives;juce::TextEditor album;juce::Label status,help;juce::TextButton scan{"Refresh drives"},start{"Extract and compare twice"},cancel{"Cancel"};
 juce::File root;std::thread worker;std::atomic<bool> stopping{false},done{true};std::atomic<int> percent{0};std::mutex mutex;std::string result;juce::StringArray names;std::function<bool()> idle;
 static std::filesystem::path path(const juce::File& f){return std::filesystem::u8path(f.getFullPathName().toStdString());}
 static std::vector<int> toc(juce::AudioCDReader& reader){
  if(reader.sampleRate!=44100||reader.numChannels!=2||reader.bitsPerSample!=16||reader.usesFloatingPointData||!reader.isCDStillPresent())throw std::runtime_error("No readable stereo audio CD");
  int n=reader.getNumTracks();if(n<1||n>99)throw std::runtime_error("No valid CD tracks");
  std::vector<int> offsets;for(int i=0;i<n;++i){if(!reader.isTrackAudio(i))throw std::runtime_error("Mixed-mode discs are not yet supported");offsets.push_back(reader.getPositionOfTrackStart(i));}offsets.push_back(reader.getPositionOfTrackStart(n));cdTracks(offsets);return offsets;
 }
 void refresh(){names=juce::AudioCDReader::getAvailableCDNames();drives.clear();for(int i=0;i<names.size();++i)drives.addItem(names[i],i+1);if(!names.isEmpty())drives.setSelectedId(1);status.setText(names.isEmpty()?"No readable audio CD found. Insert a disc and refresh.":"Select drive and enter album title.",juce::dontSendNotification);}
 void finish(std::string message){{std::lock_guard<std::mutex> guard(mutex);result=std::move(message);}done=true;}
 void extract(int index,juce::String drive,std::string title){
  juce::File stage;bool ownsStage=false;
  try{
   if(!root.isDirectory()||std::filesystem::is_symlink(path(root)))throw std::runtime_error("Unsafe archive root");
   auto open=[&](){auto current=juce::AudioCDReader::getAvailableCDNames();if(index>=current.size()||current[index]!=drive)throw std::runtime_error("CD drive list changed; refresh");std::unique_ptr<juce::AudioCDReader> reader(juce::AudioCDReader::createReaderForCD(index));if(!reader)throw std::runtime_error("Cannot open optical drive");return reader;};
   auto reader=open();auto offsets=toc(*reader);auto tracks=cdTracks(offsets);
   uint64_t frames=uint64_t(offsets.back()-offsets.front());auto free=root.getBytesFreeOnVolume();if(free>=0&&uint64_t(free)<frames*8+1048576)throw std::runtime_error("Insufficient disk space for two extraction passes");
   auto id=juce::Uuid().toString();stage=root.getChildFile(".CD staging "+id);auto final=root.getChildFile("CD Album "+id);
   if(stage.exists()||final.exists()||!stage.createDirectory().wasOk())throw std::runtime_error("Cannot create staging folder");ownsStage=true;
   auto date=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H:%M:%S").toStdString();
   uint64_t processed=0;
   auto pass=[&](CdTrack track,const juce::File& file){
    if(stopping||!reader->isCDStillPresent()||toc(*reader)!=offsets)throw std::runtime_error("Cancelled or disc changed before track read");
    std::ofstream out(path(file),std::ios::binary|std::ios::trunc);if(!out)throw std::runtime_error("Cannot open extraction WAV");
    writeCdTrack(out,track,[&](uint64_t first,int32_t* l,int32_t* r,int n){static_assert(sizeof(int32_t)==sizeof(int));int* channels[]={l,r};return reader->readSamples(channels,2,0,juce::int64(first),n);},[&]{return stopping.load();},[&](uint64_t n){processed+=n;percent=int(processed*100/(frames*2));});out.close();if(!out||std::filesystem::file_size(path(file))!=cdWaveBytes(track))throw std::runtime_error("Incomplete extraction WAV");if(stopping||!reader->isCDStillPresent()||toc(*reader)!=offsets)throw std::runtime_error("Cancelled or disc changed after track read");
   };
   auto folderFor=[&](CdTrack t){return stage.getChildFile("Original "+juce::String(t.number).paddedLeft('0',2));};
   for(auto track:tracks){auto dir=folderFor(track);if(!dir.createDirectory().wasOk())throw std::runtime_error("Cannot create track folder");pass(track,dir.getChildFile("first.wav"));}
   reader.reset();reader=open();if(toc(*reader)!=offsets)throw std::runtime_error("Disc table of contents changed between passes");
   for(auto track:tracks){auto dir=folderFor(track);auto first=dir.getChildFile("first.wav"),second=dir.getChildFile("second.wav");pass(track,second);if(!equalAssets(path(first),path(second)))throw std::runtime_error("Repeated reads disagree on track "+std::to_string(track.number));if(!second.deleteFile())throw std::runtime_error("Cannot remove temporary verification copy");
    auto key=inspectWave(path(first));ArchiveOriginal a{title+" / Track "+std::to_string(track.number),"Audio CD / two matching reader passes (not secure-rip certified)",date,key.name(),44100,2,16,track.last-track.first};
    auto target=dir.getChildFile(juce::String(a.asset));if(target.exists()||!first.moveFileTo(target))throw std::runtime_error("Cannot finalize track WAV");verifyArchiveOriginal(path(dir),a);
    auto manifest=dir.getChildFile("Original.orion-archive");auto bytes=writeArchiveOriginal(a);if(!manifest.replaceWithData(bytes.data(),bytes.size()))throw std::runtime_error("Cannot write track manifest");
   }
   if(stopping||!reader->isCDStillPresent()||toc(*reader)!=offsets)throw std::runtime_error("Cancelled or disc changed");
   std::ostringstream report;report<<"ORION CD extraction / 1\n"<<std::quoted(title)<<"\n"<<date<<"\n44100 Hz / 16-bit / stereo\nTwo matching reader passes; not AccurateRip or secure-rip certified. Windows JUCE may conceal read errors at disc end. No drive-offset correction, cache defeat or pregap extraction.\n";for(auto t:tracks)report<<t.number<<" "<<t.first<<" "<<t.last<<"\n";
   auto bytes=report.str();if(!stage.getChildFile("Album.txt").replaceWithData(bytes.data(),bytes.size()))throw std::runtime_error("Cannot save album report");
   if(stopping)throw std::runtime_error("CD extraction cancelled");std::filesystem::rename(path(stage),path(final));ownsStage=false;finish("Album archived; two passes match. Refresh original catalogue. Not secure-rip certified.");
  }catch(const std::exception& e){if(ownsStage&&!stage.deleteRecursively()){finish(std::string(e.what())+" / staging cleanup failed; see "+stage.getFullPathName().toStdString());return;}finish(e.what());}catch(...){if(ownsStage)stage.deleteRecursively();finish("Unexpected CD extraction failure");}
 }
 void begin(){if(!done||!idle()){status.setText("Stop transport and wait for any current extraction.",juce::dontSendNotification);return;}int index=drives.getSelectedId()-1;auto title=album.getText().trim().toStdString();if(index<0||index>=names.size()||title.empty()||title.size()>900||std::any_of(title.begin(),title.end(),[](unsigned char c){return c<32||c==127;})){status.setText("Choose a drive and valid album title.",juce::dontSendNotification);return;}
  if(worker.joinable())worker.join();stopping=false;done=false;percent=0;try{worker=std::thread([this,index,drive=names[index],title]{extract(index,drive,title);});}catch(const std::exception& e){finish(e.what());}timerCallback();
 }
 void timerCallback()override{bool busy=!done;scan.setEnabled(!busy);start.setEnabled(!busy);drives.setEnabled(!busy);album.setEnabled(!busy);cancel.setEnabled(busy);if(busy)status.setText((stopping?"Cancelling / ":"Extracting / ")+juce::String(percent.load())+"%",juce::dontSendNotification);else if(worker.joinable()){worker.join();std::lock_guard<std::mutex> guard(mutex);status.setText(juce::String(result),juce::dontSendNotification);}}
public:
 CdArchivePanel(juce::File directory,std::function<bool()> canStart):root(std::move(directory)),idle(std::move(canStart)){
  for(auto* c:std::array<juce::Component*,7>{&drives,&album,&status,&help,&scan,&start,&cancel})addAndMakeVisible(*c);
  album.setTextToShowWhenEmpty("Album title / artist",juce::Colours::grey);help.setText("Audio CDs only. Original 44.1 kHz / 16-bit stereo. Two matching reads are not secure ripping; Windows reader can conceal errors at the disc end. No drive-offset correction or pregap extraction. Close or Cancel to abort.",juce::dontSendNotification);help.setJustificationType(juce::Justification::topLeft);
  scan.onClick=[this]{refresh();};start.onClick=[this]{begin();};cancel.onClick=[this]{stopping=true;};setSize(760,260);refresh();timerCallback();startTimerHz(5);
 }
 ~CdArchivePanel()override{stopTimer();stopping=true;if(worker.joinable())worker.join();}
 void resized()override{auto r=getLocalBounds().reduced(12);auto a=r.removeFromTop(38);drives.setBounds(a.removeFromLeft(a.getWidth()*2/3).reduced(2));scan.setBounds(a.reduced(2));album.setBounds(r.removeFromTop(38).reduced(2));status.setBounds(r.removeFromBottom(38));auto buttons=r.removeFromBottom(38);start.setBounds(buttons.removeFromLeft(buttons.getWidth()*2/3).reduced(2));cancel.setBounds(buttons.reduced(2));help.setBounds(r.reduced(2));}
};
}
#endif
