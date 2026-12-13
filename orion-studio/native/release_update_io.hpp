#pragma once
#include "release_update.hpp"
#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include <atomic>
#include <memory>
namespace orion {
struct UpdateTransfer {std::atomic<bool> cancel{false};std::atomic<uint64_t> received{0};uint64_t total=0;};
struct VerifiedInstaller{juce::File file;juce::String hash;uint64_t bytes=0;};
inline void verifyDownloadedInstaller(const VerifiedInstaller& i){
 if(!i.file.existsAsFile()||i.file.getSize()<0||!validUpdateLength(uint64_t(i.file.getSize()),i.bytes)||i.hash.length()!=64||juce::SHA256(i.file).toHexString()!=i.hash)throw std::runtime_error("Installer size or SHA-256 verification failed");
}
inline std::unique_ptr<juce::InputStream> openUpdateStream(const juce::URL& url){
 int status=0;auto stream=url.createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs(15000).withStatusCode(&status).withExtraHeaders("User-Agent: ORION-Studio\r\n"));
 if(!stream||status!=200)throw std::runtime_error("Update server did not return a downloadable file");return stream;
}
inline void copyUpdateStream(juce::InputStream& in,const juce::File& destination,UpdateTransfer& transfer){
 if(!validUpdateLength(transfer.total,transfer.total))throw std::runtime_error("Invalid update size");
 if(destination.exists())throw std::runtime_error("Update staging path already exists");
 auto out=destination.createOutputStream();if(!out||!out->openedOk())throw std::runtime_error("Cannot create update staging file");
 std::array<char,65536> buffer{};uint64_t total=0;
 while(true){if(transfer.cancel.load())throw std::runtime_error("Update download cancelled");int n=in.read(buffer.data(),int(buffer.size()));if(n<0)throw std::runtime_error("Update download read failed");if(n==0)break;if(uint64_t(n)>transfer.total-total)throw std::runtime_error("Installer exceeds published size");if(!out->write(buffer.data(),size_t(n)))throw std::runtime_error("Update download write failed");total+=uint64_t(n);transfer.received=total;}
 out->flush();if(out->getStatus().failed())throw std::runtime_error("Cannot flush update file");out.reset();if(!validUpdateLength(total,transfer.total))throw std::runtime_error("Incomplete installer download");
}
inline VerifiedInstaller downloadUpdate(const std::string& version,const juce::File& root,UpdateTransfer& transfer){
 if(!parseReleaseVersion(version)||!validUpdateLength(transfer.total,transfer.total))throw std::runtime_error("Invalid update release");
 const auto name=releaseInstallerName(version);const auto url=juce::String("https://github.com/butterfish1918-stack/butterfish1918.github.io/releases/download/orion-studio-v")+juce::String(version)+"/"+juce::String(name);
 auto checksum=openUpdateStream(juce::URL(url+".sha256"));juce::MemoryBlock text;checksum->readIntoMemoryBlock(text,513);
 if(text.getSize()>512)throw std::runtime_error("Checksum file too large");auto hash=parseReleaseChecksum(std::string(static_cast<const char*>(text.getData()),text.getSize()),name);checksum.reset();
 if(transfer.cancel.load())throw std::runtime_error("Update download cancelled");auto folder=root.getChildFile(juce::Uuid().toString());if(!folder.createDirectory().wasOk())throw std::runtime_error("Cannot create update staging folder");
 auto partial=folder.getChildFile("download.part"),final=folder.getChildFile(juce::String(name));
 try{auto stream=openUpdateStream(juce::URL(url));copyUpdateStream(*stream,partial,transfer);stream.reset();if(transfer.cancel.load())throw std::runtime_error("Update download cancelled");verifyDownloadedInstaller({partial,juce::String(hash),transfer.total});if(!partial.moveFileTo(final))throw std::runtime_error("Cannot finalize verified installer");return {final,juce::String(hash),transfer.total};}
 catch(...){partial.deleteFile();folder.deleteFile();throw;}
}
}
