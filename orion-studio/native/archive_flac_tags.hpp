#pragma once
#include "archive_album.hpp"
namespace orion {
using FlacBytes=std::vector<unsigned char>;
inline void flac32(FlacBytes& b,uint32_t n,bool little){for(int i=0;i<4;++i)b.push_back(static_cast<unsigned char>(n>>(8*(little?i:3-i))));}
inline void flacString(FlacBytes& b,const std::string& s,bool little){flac32(b,uint32_t(s.size()),little);b.insert(b.end(),s.begin(),s.end());}
struct FlacTagBlock{unsigned type;FlacBytes bytes;};
inline FlacTagBlock flacComments(const std::vector<std::pair<std::string,std::string>>& tags){
 FlacTagBlock block{4,{}};auto& b=block.bytes;flacString(b,"ORION Studio",true);flac32(b,uint32_t(tags.size()),true);
 if(tags.size()>32)throw std::runtime_error("Too many FLAC tags");
 for(auto& t:tags){if(t.first.empty()||t.first.size()>64||!std::all_of(t.first.begin(),t.first.end(),[](unsigned char c){return c>=32&&c<=125&&c!='=';})||!editionText(t.second,2048))throw std::runtime_error("Invalid FLAC tag");flacString(b,t.first+"="+t.second,true);}return block;
}
inline FlacTagBlock flacPicture(const FlacBytes& image){
 bool png=image.size()>=24&&std::equal(image.begin(),image.begin()+8,std::array<unsigned char,8>{137,80,78,71,13,10,26,10}.begin());bool jpg=image.size()>=4&&image[0]==255&&image[1]==216&&image[2]==255&&image[image.size()-2]==255&&image.back()==217;
 if((!png&&!jpg)||image.size()>8*1024*1024)throw std::runtime_error("Cover must be PNG/JPEG up to 8 MiB for embedded FLAC");
 FlacTagBlock p{6,{}};auto& b=p.bytes;flac32(b,3,false);flacString(b,png?"image/png":"image/jpeg",false);flacString(b,"Front cover",false);
 for(int i=0;i<4;++i)flac32(b,0,false);flac32(b,uint32_t(image.size()),false);b.insert(b.end(),image.begin(),image.end());return p;
}
inline void rewriteFlacMetadata(std::istream& in,std::ostream& out,const std::vector<FlacTagBlock>& tags){
 char magic[4];if(!in.read(magic,4)||std::string(magic,4)!="fLaC")throw std::runtime_error("Invalid FLAC magic");
 std::vector<FlacTagBlock> blocks;bool last=false;size_t total=0;int count=0;while(!last){unsigned char h[4];if(!in.read(reinterpret_cast<char*>(h),4))throw std::runtime_error("Truncated FLAC metadata");last=(h[0]&128)!=0;unsigned type=h[0]&127;size_t n=(size_t(h[1])<<16)|(size_t(h[2])<<8)|h[3];if(++count>128||(total+=n)>32*1024*1024||type==127||(count==1&&(type!=0||n!=34))||(count>1&&type==0))throw std::runtime_error("Invalid FLAC metadata");FlacBytes b(n);if(n&&!in.read(reinterpret_cast<char*>(b.data()),std::streamsize(n)))throw std::runtime_error("Truncated FLAC block");if(type!=4&&type!=6&&type!=1)blocks.push_back({type,std::move(b)});}
 for(auto& tag:tags){if((tag.type!=4&&tag.type!=6)||tag.bytes.size()>0xffffff)throw std::runtime_error("Invalid FLAC replacement tag");blocks.push_back(tag);}out.write("fLaC",4);
 for(size_t i=0;i<blocks.size();++i){auto& b=blocks[i];auto n=b.bytes.size();unsigned char h[]={static_cast<unsigned char>(b.type|(i+1==blocks.size()?128:0)),static_cast<unsigned char>(n>>16),static_cast<unsigned char>(n>>8),static_cast<unsigned char>(n)};out.write(reinterpret_cast<char*>(h),4);if(n)out.write(reinterpret_cast<const char*>(b.bytes.data()),std::streamsize(n));}
 std::array<char,65536> buf{};while(in){in.read(buf.data(),buf.size());auto n=in.gcount();if(n)out.write(buf.data(),n);if(!out)throw std::runtime_error("FLAC copy failed");}if(!in.eof()||in.bad()||!out)throw std::runtime_error("FLAC rewrite failed");
}
inline void tagFlacFile(const std::filesystem::path& file,const std::vector<std::pair<std::string,std::string>>& tags,const std::filesystem::path& artwork={}){
 if(std::filesystem::is_symlink(file)||!std::filesystem::is_regular_file(file))throw std::runtime_error("Unsafe FLAC target");
 auto size=std::filesystem::file_size(file);auto changed=std::filesystem::last_write_time(file);
 std::vector<FlacTagBlock> blocks{flacComments(tags)};if(!artwork.empty()){if(!std::filesystem::is_regular_file(artwork)||std::filesystem::file_size(artwork)>8*1024*1024)throw std::runtime_error("Invalid FLAC cover size");std::ifstream a(artwork,std::ios::binary);FlacBytes b(size_t(std::filesystem::file_size(artwork)));if(b.empty()||!a.read(reinterpret_cast<char*>(b.data()),std::streamsize(b.size())))throw std::runtime_error("Cannot read cover");blocks.push_back(flacPicture(b));}
 auto temp=file;temp+=".tagging";if(std::filesystem::exists(temp)||std::filesystem::is_symlink(temp))throw std::runtime_error("Tag staging exists");try{{std::ifstream in(file,std::ios::binary);std::ofstream out(temp,std::ios::binary);if(!in||!out)throw std::runtime_error("Cannot stage tags");rewriteFlacMetadata(in,out,blocks);out.close();if(!out)throw std::runtime_error("Cannot flush tags");}if(std::filesystem::is_symlink(file)||!std::filesystem::is_regular_file(file)||std::filesystem::file_size(file)!=size||std::filesystem::last_write_time(file)!=changed)throw std::runtime_error("FLAC changed during tagging");
 // Replace using a single filesystem rename. Never delete the old file first; if replacement fails, leave it intact.
 std::filesystem::rename(temp,file);}catch(...){std::error_code ec;std::filesystem::remove(temp,ec);throw;}
}
}
