#pragma once
#include "../guest/render_packet.h"
#include "../guest/shader_constant_cache.h"
#include <array>
#include <cstring>
namespace superman_returns::graphics::vulkan {
// Comparisons use bounded host storage, never mapped write-combined memory.
class ConstantBankCache {
public:
  struct Reuse {bool vs=false,ps=false;uint32_t vs_offset=0,ps_offset=0;};
  void Reset() {chunk_=nullptr;serial_=0;}
  template<class Constants> Reuse Find(uint64_t serial,const void* chunk,const Constants& value,
                                      const guest::ShaderConstantUsage& vs={},const guest::ShaderConstantUsage& ps={}) const {
    if(!chunk || chunk!=chunk_ || !serial || serial!=serial_) return {};
    return {guest::EqualShaderConstants(vs_,std::span<const uint32_t,1024>(value.vs.data(),1024),vs),
            guest::EqualShaderConstants(ps_,std::span<const uint32_t,1024>(value.ps.data(),1024),ps),vs_offset_,ps_offset_};
  }
  template<class Constants> void Commit(uint64_t serial,const void* chunk,uint32_t offset,const Constants& value,Reuse reuse) {
    if(chunk!=chunk_ || serial!=serial_) reuse={};
    if(!reuse.vs) {std::memcpy(vs_.data(),value.vs.data(),sizeof(vs_));vs_offset_=offset;}
    if(!reuse.ps) {std::memcpy(ps_.data(),value.ps.data(),sizeof(ps_));ps_offset_=offset;}
    serial_=serial;chunk_=chunk;
  }
private:
  std::array<uint32_t,1024> vs_{},ps_{};
  uint64_t serial_=0;const void* chunk_=nullptr;uint32_t vs_offset_=0,ps_offset_=0;
};
// Reuse by identity, without reading the bank: the packets share an unchanged float constant bank between draws as
// one immutable snapshot object (a new object only when the bank changed). A draw whose VS (PS) bank is the same
// object as the one last copied into this submission's current constant chunk binds that copy (its offset) instead
// of copying the 4 KB again: the same bytes by construction. The snapshots compared are held here, so their
// addresses cannot be reused by a new snapshot while they are remembered.
class ConstantSnapshotReuse {
public:
  using Reuse=ConstantBankCache::Reuse;
  void Reset() {banks_={};}
  Reuse Find(uint64_t serial,const void* chunk,const guest::PacketConstants& value) const {
    Reuse reuse;
    if(!serial || !chunk) return reuse;
    if(Same(banks_[0],serial,chunk,value.vs.SharedSnapshot())) {reuse.vs=true;reuse.vs_offset=banks_[0].offset;}
    if(Same(banks_[1],serial,chunk,value.ps.SharedSnapshot())) {reuse.ps=true;reuse.ps_offset=banks_[1].offset;}
    return reuse;
  }
  // After the draw's block was written at `offset` (banks that were not reused were copied there).
  void Commit(uint64_t serial,const void* chunk,uint32_t offset,const guest::PacketConstants& value,Reuse reuse) {
    if(!reuse.vs) banks_[0]={value.vs.SharedSnapshot(),chunk,serial,offset};
    if(!reuse.ps) banks_[1]={value.ps.SharedSnapshot(),chunk,serial,offset};
  }
private:
  struct Bank {std::shared_ptr<const guest::FloatConstantBank> snapshot;const void* chunk=nullptr;uint64_t serial=0;uint32_t offset=0;};
  static bool Same(const Bank& bank,uint64_t serial,const void* chunk,const std::shared_ptr<const guest::FloatConstantBank>& snapshot) {
    return snapshot && bank.snapshot==snapshot && bank.chunk==chunk && bank.serial==serial;
  }
  std::array<Bank,2> banks_{};
};
}
