// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <span>
#include <vector>
#include <cstddef>
namespace Vulkan::TlouFsrBlur {
// Captured 440ca07c: flags = UBO[88], blur branch = (flags & 8) != 0.
// The other branch samples the original full-resolution sharp scene.
// Only change the AND operand after validating its complete dataflow.
inline bool Patch(std::vector<uint32_t>& words) {
    if (words.size()<5 || words[0]!=0x07230203u || words[3]>65536u) return false;
    const uint32_t bound=words[3];
    std::vector<size_t> def(bound);
    std::vector<uint32_t> constants(bound,~0u);
    auto op=[&](size_t i){return words[i]&65535u;};
    auto len=[&](size_t i){return words[i]>>16;};
    for(size_t i=5;i<words.size();) {
        const auto n=len(i), o=op(i);
        if(!n || i+n>words.size()) return false;
        if((o==43 || o==65 || o==61 || o==199 || o==171) && n>=4 && words[i+2]<bound) {
            def[words[i+2]]=i;
            if(o==43 && n==4) constants[words[i+2]]=words[i+3];
        }
        i+=n;
    }
    auto val=[&](uint32_t id){return id<bound?constants[id]:~0u;};
    auto at=[&](uint32_t id){return id<bound?def[id]:size_t(0);};
    size_t match=0; uint32_t zero=0;
    for(size_t i=5;i<words.size();i+=len(i)) {
        if(op(i)!=199 || len(i)!=5 || val(words[i+4])!=8) continue;
        const auto load=at(words[i+3]);
        if(!load || op(load)!=61 || len(load)!=4) continue;
        const auto ptr=at(words[load+3]);
        if(!ptr || op(ptr)!=65 || len(ptr)!=6 || val(words[ptr+4])!=0 ||
           val(words[ptr+5])!=88) continue;
        const auto cmp=i+len(i);
        if(cmp>=words.size() || op(cmp)!=171 || len(cmp)!=5 ||
           words[cmp+3]!=words[i+2] || val(words[cmp+4])!=0) continue;
        zero=words[cmp+4];
        const auto zdef=at(zero);
        if(!zdef || words[zdef+1]!=words[i+1]) continue;
        // The condition must actually control a structured selection.
        bool branch=false;
        for(size_t b=cmp+len(cmp);b<words.size();b+=len(b)) {
            if(op(b)==250 && len(b)>=4 && words[b+1]==words[cmp+2]) {branch=true;break;}
            if(op(b)==248) break;
        }
        if(!branch || match) return false;
        match=i;
    }
    if(!match) return false;
    words[match+4]=zero;
    return true;
}
}
