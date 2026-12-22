#include "stream.hpp"
#include <cassert>
#include <sstream>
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
}
