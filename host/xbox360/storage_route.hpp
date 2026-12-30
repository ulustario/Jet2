#pragma once
#include <string>
namespace jet2::xbox360 {
enum class StorageRoot { Data, OriginalDisc, Save, Cache, Graffiti, Native, Unsupported };
struct StorageRoute { StorageRoot root=StorageRoot::Unsupported; std::string relative; };
inline char ascii_lower(char c) { return c>='A'&&c<='Z'?char(c+32):c; }
inline bool lower_equal(const std::string& value,const char* expected) {
    std::size_t n=0;
    for(;expected[n]&&n<value.size();n++)if(ascii_lower(value[n])!=expected[n])return false;
    return n==value.size()&&!expected[n];
}
inline StorageRoute storage_route(const char* name) {
    if(!name||!*name)return {};
    std::string path(name);
    for(char& c:path)if(c=='\\')c='/';
    StorageRoot root=StorageRoot::Native;
    std::size_t at=0;
    const auto colon=path.find(':');
    std::string native_prefix;
    if(colon!=std::string::npos) {
        const auto drive=path.substr(0,colon);
        if(drive.size()==1) {
            switch(ascii_lower(drive[0])) {
            case 'a':case 'd':root=StorageRoot::Data;break;
            case 't':case 'u':root=StorageRoot::Save;break;
            case 'z':root=StorageRoot::Cache;break;
            default:return {};
            }
        } else {
            // Le unità xsdk sono nomi espliciti, non lettere DOS.
            if(!(lower_equal(drive,"game")||lower_equal(drive,"hdd")||lower_equal(drive,"usb")||
                 lower_equal(drive,"usb0")||lower_equal(drive,"usb1")||lower_equal(drive,"usb2")||
                 lower_equal(drive,"mu")||lower_equal(drive,"mu0")||lower_equal(drive,"mu1")||lower_equal(drive,"dvd")))return {};
            native_prefix=drive+":/";
        }
        at=colon+1;
    } else if(path[0]=='/')return {}; // non aprire device raw a partire da percorsi del gioco
    std::string rest;
    bool first=true;
    while(at<path.size()) {
        auto end=path.find('/',at);
        if(end==std::string::npos)end=path.size();
        auto part=path.substr(at,end-at);
        at=end+1;
        if(part.empty()||part==".")continue;
        if(part==".."||part.find(':')!=std::string::npos)return {};
        if(first) {
            first=false;
            if(part[0]=='$') {
                if(root==StorageRoot::Data&&lower_equal(part,"$disc"))root=StorageRoot::OriginalDisc;
                else if(root==StorageRoot::Save&&lower_equal(part,"$graffiti"))root=StorageRoot::Graffiti;
                else return {}; // $custom/$net non appartengono allo storage offline
                continue;
            }
        }
        if(!rest.empty())rest+='/';
        rest+=part;
    }
    if(root==StorageRoot::Native)rest=native_prefix+rest;
    return {root,rest};
}
}
