// Parser host della stessa intestazione usata da WideRelocateCacheTable.
#include "JSRF/Files/Xbox360Cache.hpp"
#include <fstream>
#include <iterator>
#include <iostream>
#include <string>
#include <vector>
#include <cstdio>
using jet2::xbox360::disc::CachePathPlan;
using jet2::xbox360::disc::cache_path_plan;
int main(int argc,char** argv){
    if(argc!=2)return 1;
    for(unsigned i=0;i<9;++i){
        char file[96],expected[96];
        std::snprintf(file,sizeof file,"/fixture/Media/Cache/Cache%02u.tbl",i);
        std::snprintf(expected,sizeof expected,"D:\\Media\\Cache\\Payload%02u.bin",i);
        std::ifstream input(std::string(argv[1])+file,std::ios::binary);
        std::vector<char> table((std::istreambuf_iterator<char>(input)),{});
        CachePathPlan plan;
        if(table.size()!=4096||!cache_path_plan(table.data(),table.size(),plan)||
           plan.array!=8||plan.paths.size()!=1||plan.paths[0]!=12||
           std::string(table.data()+plan.paths[0])!=expected)return 2;
        // Troncamento prima del terminatore e offset sovrapposto ai metadati.
        if(cache_path_plan(table.data(),12+std::strlen(expected),plan))return 3;
        table[8]=8;
        if(cache_path_plan(table.data(),table.size(),plan))return 4;
        std::uint32_t row[8]{};
        if(jet2::xbox360::disc::cache_done(row,1))return 5;
        row[0]=1;
        if(!jet2::xbox360::disc::cache_done(row,1))return 6;
    }
    std::cout<<"JET2_TITLE_CACHE_HOST PASS: nine actual cache path plans, bitmap, malformed offsets rejected\n";
}
