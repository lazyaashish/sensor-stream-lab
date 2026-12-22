#pragma once
#include <charconv>
#include <cstdint>
#include <istream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace lab {
struct Reading { std::uint32_t seq; int milli_c; unsigned pm25; };
template<class T> bool number(std::string_view field,T& out) {
    if(field.empty()) return false;
    const auto result=std::from_chars(field.data(),field.data()+field.size(),out);
    return result.ec==std::errc{} && result.ptr==field.data()+field.size();
}
inline std::optional<Reading> parse(std::string_view line) {
    const auto a=line.find(',');
    if(a==line.npos) return {};
    const auto b=line.find(',',a+1);
    if(b==line.npos) return {};
    Reading r{};
    if(!number(line.substr(0,a),r.seq)||!number(line.substr(a+1,b-a-1),r.milli_c)||
       !number(line.substr(b+1),r.pm25)||r.milli_c < -50000||r.milli_c > 100000||r.pm25>2000) return {};
    return r;
}
class Ring {
    std::vector<Reading> slots_;
    std::size_t head_=0,size_=0;
public:
    explicit Ring(std::size_t capacity):slots_(checked(capacity)) {}
    bool push(Reading item) {
        if(size_==slots_.size()) return false;
        slots_[(head_+size_)%slots_.size()]=item; ++size_; return true;
    }
    std::optional<Reading> pop() {
        if(!size_) return {};
        const auto item=slots_[head_]; head_=(head_+1)%slots_.size(); --size_; return item;
    }
private:
    static std::size_t checked(std::size_t n) {
        if(n<1||n>4096) throw std::invalid_argument("capacity outside 1..4096");
        return n;
    }
};
enum class OverflowPolicy { DropNewest, DropOldest };

struct Counts {
    std::uint64_t records=0, malformed=0, stale=0, missing=0, overflow=0, emitted=0;
};
// Reads one physical line into fixed storage. Discards the rest of oversized lines.
inline bool read_record(std::istream& in, Counts& counters, Ring& ring, std::optional<std::uint32_t>& previous,
                        OverflowPolicy policy = OverflowPolicy::DropNewest) {
    char buffer[64]; std::size_t count=0; bool over=false,seen=false;
    for(char c;in.get(c);) {
        seen=true;
        if(c=='\n') break;
        if(count<sizeof(buffer)) buffer[count++]=c; else over=true;
    }
    if(!seen) return false;
    ++counters.records;
    if(count&&buffer[count-1]=='\r') --count;
    const auto item=over?std::nullopt:parse(std::string_view(buffer,count));
    if(!item) {++counters.malformed; return true;}
    if(previous) {
        const std::uint32_t distance=item->seq-*previous;
        if(distance==0||distance>=0x80000000u) {++counters.stale; return true;}
        counters.missing+=distance-1;
    }
    previous=item->seq;
    if(!ring.push(*item)) {
        ++counters.overflow;
        if(policy==OverflowPolicy::DropOldest) {
            ring.pop();
            ring.push(*item);
        }
    }
    return true;
}
}
