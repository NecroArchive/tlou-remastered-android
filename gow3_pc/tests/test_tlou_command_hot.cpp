// SPDX-License-Identifier: GPL-2.0-or-later
#include "shader_recompiler/tlou_user_words.h"
#include "video_core/renderer_vulkan/tlou_command_hot.h"
#include <array>
#include <cassert>
#include <vector>
using namespace Vulkan::Detail;
struct Node { int parent; unsigned offset, extent; bool dynamic; };
int main() {
    std::array<unsigned char, 1024> src{}, dst{}, ref{};
    for (unsigned i=0;i<src.size();i++) src[i]=i*17;
    for (unsigned n=0;n<=512;n++) for (unsigned j=0;j<32;j++) {
        dst.fill(42);
        ref=dst;
        std::memcpy(ref.data()+j,src.data()+31-j,n);
        CopyCommandBytes(dst.data()+j,src.data()+31-j,n);
        assert(dst==ref);
        if (n%4==0) {
            dst.fill(42);
            Shader::CopyUserWords(dst.data()+j,src.data()+31-j,n/4);
            assert(dst==ref);
        }
        assert(SnapshotPrefix(src.data()+31-j,n,dst.data()+j,n)==0);
        if (n) {
            assert(SnapshotPrefix(src.data()+31-j,n,dst.data()+j,n-1)==n);
            dst[j+n-1]^=1;
            assert(SnapshotPrefix(src.data()+31-j,n,dst.data()+j,n)==n);
        }
    }
    std::uint64_t leaf=0x123456, root=reinterpret_cast<std::uintptr_t>(&leaf);
    std::vector<Node> nodes{{-1,0,8,false},{0,0,8,false}};
    unsigned reads=0;
    auto check=[&](std::uint64_t dirty){
        return CleanSrt(nodes,std::as_bytes(std::span{&root,1}),
            [&](auto a,auto n){++reads;return a==root && n==8;},
            [&](auto addr,auto){return addr==dirty;});
    };
    assert(!check(root) && reads==0);
    assert(!check(leaf) && reads==1);
    assert(check(1) && reads==2);
    nodes[0].dynamic=true;
    assert(check(leaf) && reads==2);
    nodes[0]={-1,8,8,false};
    assert(check(leaf) && reads==2);
    nodes.resize(17);
    assert(!check(1));
}
