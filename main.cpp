#include "stream.hpp"
#include <iostream>
#include <sstream>

int main(int argc,char** argv) {
    lab::OverflowPolicy policy=lab::OverflowPolicy::DropNewest;
    if(argc>1 && std::string_view(argv[1])=="--drop-oldest") {
        policy=lab::OverflowPolicy::DropOldest;
        --argc;
        ++argv;
    }
    unsigned capacity=3,batch=4;
    const bool demo=argc==2&&std::string_view(argv[1])=="--demo";
    if(!demo && (argc!=3||!lab::number(argv[1],capacity)||!lab::number(argv[2],batch)||
       !capacity||capacity>4096||!batch||batch>4096)) {
        std::cerr<<"Usage: sensor-stream [--drop-oldest] --demo | sensor-stream [--drop-oldest] CAPACITY BATCH < synthetic.csv\n"; return 2;
    }
    std::istringstream fixture("4294967294,21000,12\n4294967295,21500,13\n0,22000,14\n1,22500,15\n"
        "2,23000,16\nbad,row\n2,23000,16\n4,24000,18\n");
    auto& input=demo?static_cast<std::istream&>(fixture):std::cin;
    std::cout<<"source="<<(demo?"built-in synthetic readings":"input stream (demo schema; provenance unverified)")<<"\n";
    std::cout<<"seq,temp_millic,pm25_ug_m3\n";
    lab::Ring ring(capacity); lab::Counts counts; std::optional<std::uint32_t> previous;
    auto drain=[&] {
        while(auto r=ring.pop()) {
            std::cout<<r->seq<<','<<r->milli_c<<','<<r->pm25<<'\n'; ++counts.emitted;
        }
    };
    while(lab::read_record(input,counts,ring,previous,policy)) if(counts.records%batch==0) drain();
    drain();
    std::cout<<"records="<<counts.records<<" malformed="<<counts.malformed<<" stale="<<counts.stale
        <<" missing="<<counts.missing<<" overflow="<<counts.overflow<<" emitted="<<counts.emitted<<'\n';
    return input.bad()||!std::cout?1:0;
}
