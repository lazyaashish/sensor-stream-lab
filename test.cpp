#include "stream.hpp"
#include <cassert>
#include <sstream>
#include <deque>
#include <random>
#include <string>
// Seeded reference simulation using a separate queue container.
void stress(lab::OverflowPolicy policy,std::size_t capacity) {
    std::mt19937 random(0x5EEDu);
    lab::Ring ring(capacity);
    lab::Counts counts;
    std::optional<std::uint32_t> previous;
    std::deque<std::uint32_t> expected;
    std::uint32_t seq=4294967280u;
    std::uint64_t expectedDrops=0;
    auto pop=[&] {
        const auto reading=ring.pop();
        assert(static_cast<bool>(reading)==!expected.empty());
        if(reading) {
            assert(reading->seq==expected.front());
            expected.pop_front(); ++counts.emitted;
        }
    };
    for(unsigned i=0;i<10000;++i,++seq) {
        const auto milli_c=16000u+random()%12000u;
        const auto pm25=random()%101u;
        std::istringstream record(std::to_string(seq)+','+std::to_string(milli_c)+','+std::to_string(pm25));
        assert(lab::read_record(record,counts,ring,previous,policy));
        if(expected.size()==capacity) {
            ++expectedDrops;
            if(policy==lab::OverflowPolicy::DropOldest) {
                expected.pop_front(); expected.push_back(seq);
            }
        } else expected.push_back(seq);
        if(random()%4u==0) {
            pop();
            if(random()%2u==0) pop();
        }
    }
    while(!expected.empty()) pop();
    pop();
    assert(expectedDrops>0&&counts.overflow==expectedDrops);
    assert(counts.records==10000&&counts.records==counts.emitted+counts.overflow);
    assert(counts.stale==0&&counts.malformed==0&&counts.missing==0);
}
int main() {
    for(const auto* bad:{"-1,0,12","4294967296,0,12","1, 0,12","1,0,2001","1,-50001,0",
                         "1,1e3,3","1,0,0,","1,,0","1,0,0x","1,2147483648,1"})
        assert(!lab::parse(bad));
    assert(lab::parse("4294967295,-50000,2000"));
    bool rejected=false;
    try {lab::Ring invalid(0);} catch(const std::invalid_argument&) {rejected=true;}
    assert(rejected);
    lab::Ring ring(2);
    assert(ring.push({1,0,0})); assert(ring.push({2,0,0}));
    assert(!ring.push({3,0,0}));
    assert(ring.pop()->seq==1);
    assert(ring.push({3,0,0}));
    assert(ring.pop()->seq==2); assert(ring.pop()->seq==3); assert(!ring.pop());
    lab::Ring single(1); lab::Counts counts; std::optional<std::uint32_t> prev;
    std::istringstream in("4294967295,0,0\r\n0,0,0\n0,0,0\n4294967295,0,0\n2147483648,0,0\n"+
        std::string(65,'1')+"\n2,0,0");
    while(lab::read_record(in,counts,single,prev)) {}
    assert(counts.records==7&&counts.overflow==2&&counts.stale==3&&counts.missing==1&&counts.malformed==1);
    assert(single.pop()->seq==4294967295u);
    for(const auto policy:{lab::OverflowPolicy::DropNewest,lab::OverflowPolicy::DropOldest})
        for(const auto capacity:{1u,3u,17u}) stress(policy,capacity);
}
