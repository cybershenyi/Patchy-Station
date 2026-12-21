// One threadgroup per wet tile. The stroke snapshot and the per-pixel coverage
// cap stay on the host too, so a failed command can be retried on the CPU.
namespace {
constexpr char paint_source[] = R"metal(
#include <metal_stdlib>
using namespace metal;
struct Block {
  uint left,top,right,bottom;
  uint x0,y0,x1,y1;
  float u[64], v[64];
  float caps[4096];
  uchar source[16384], current[16384];
};
struct Paint {
  uint channels,skipBack,r,g,b,spaced;
  float dx,dy,inv,scale,opacity;
};
kernel void paint_round(device Block* blocks [[buffer(0)]],
                        device const uint* cellIndices [[buffer(1)]],
                        constant Paint& a [[buffer(2)]],
                        uint2 group [[threadgroup_position_in_grid]],
                        uint tid [[thread_index_in_threadgroup]]) {
  device Block& block=blocks[cellIndices[group.y]];
  const uint x=tid&63u;
  const float u=block.u[x];
  uint lo=64u,hi=0u;
  const float3 rgb=float3(a.r,a.g,a.b);
  for(uint y=tid>>6; y<block.bottom; y+=4u) {
    if (x<block.left || x>=block.right || y<block.top) continue;
    float v=block.v[y];
    float proj=fma(u,a.dx,v*a.dy);
    if (a.skipBack && proj<=0.f) continue;
    float t=clamp(proj*a.inv,0.f,1.f);
    float dx=fma(-t,a.dx,u), dy=fma(-t,a.dy,v);
    float f=fma(-fma(dx,dx,dy*dy),a.scale,1.f);
    if (f<=0.f) continue;
    uint i=64u*y+x;
    for (int step=0;step<4;++step) f*=f;
    float alpha;
    if (a.spaced) {
      f*=f; f*=f;
      alpha=min(a.opacity,1.f-(1.f-block.caps[i])*(1.f-a.opacity*f));
    } else {
      float halo=(f*f)*f;
      float middle=halo*halo;
      alpha=a.opacity*fma(.6f,middle*middle,.4f*halo);
    }
    if (alpha<.5f/255.f || alpha<=block.caps[i]) continue;
    block.caps[i]=alpha;
    device uchar* src=block.source+i*a.channels;
    device uchar* dst=block.current+i*a.channels;
    float weight=a.channels==4 ? (float(src[3])/255.f)*(1.f-alpha) : 1.f-alpha;
    float outA=alpha+weight;
    float3 original=float3(src[0],src[1],src[2]);
    float3 c=rgb;
    if (a.channels==4) {
      if (weight>0.f) c=fma(rgb,alpha,original*weight)/outA;
    } else if (alpha<.999f) c=fma(rgb,alpha,original*weight);
    uchar4 px=uchar4(round(clamp(float4(c,outA*255.f),0.f,255.f)));
    if (dst[0]==px.r && dst[1]==px.g && dst[2]==px.b && (a.channels==3 || dst[3]==px.a)) continue;
    dst[0]=px.r; dst[1]=px.g; dst[2]=px.b;
    if (a.channels==4) dst[3]=px.a;
    lo=min(lo,y); hi=max(hi,y+1u);
  }
  threadgroup atomic_uint bounds[4];
  if(tid<4) atomic_store_explicit(bounds+tid,tid<2?64u:0u,memory_order_relaxed);
  threadgroup_barrier(mem_flags::mem_threadgroup);
  if (hi!=0) {
    atomic_fetch_min_explicit(bounds,x,memory_order_relaxed);
    atomic_fetch_min_explicit(bounds+1,lo,memory_order_relaxed);
    atomic_fetch_max_explicit(bounds+2,x+1u,memory_order_relaxed);
    atomic_fetch_max_explicit(bounds+3,hi,memory_order_relaxed);
  }
  threadgroup_barrier(mem_flags::mem_threadgroup);
  if (tid==0) {
    block.x0=atomic_load_explicit(bounds,memory_order_relaxed);
    block.y0=atomic_load_explicit(bounds+1,memory_order_relaxed);
    block.x1=atomic_load_explicit(bounds+2,memory_order_relaxed);
    block.y1=atomic_load_explicit(bounds+3,memory_order_relaxed);
  }
}
)metal";

struct PaintBlock {
  uint32_t left,top,right,bottom,x0,y0,x1,y1;
  float u[64],v[64],caps[4096];
  uchar source[16384],current[16384];
};
static_assert(sizeof(PaintBlock)==49696);

id<MTLComputePipelineState> paint_pipeline(MetalPreview& gpu) {
  // Keep precision settings local. A paint shader failure must not disable
  // the other Metal paths in this file.
  static id<MTLComputePipelineState> pipeline = [&]() -> id<MTLComputePipelineState> {
    NSError* error=nil;
    MTLCompileOptions* options=[MTLCompileOptions new];
    options.fastMathEnabled=NO;
    auto lib=[gpu.device newLibraryWithSource:[NSString stringWithUTF8String:paint_source] options:options error:&error];
    auto function=[lib newFunctionWithName:@"paint_round"];
    auto result=function ? [gpu.device newComputePipelineStateWithFunction:function error:&error] : nil;
    if(!result && gpu.trace) NSLog(@"Patchy Metal paint unavailable: %@",error);
    return result;
  }();
  return pipeline;
}
// Only the current stroke can reuse a tile. Pixel bytes and caps are written
// back after every command, so invalidation never has to wait for a readback.
struct PaintCache {
  id<MTLBuffer> blocks=nil, cellIndices=nil;
  std::unordered_map<uint64_t,uint32_t> indices;
  const void* owner=nullptr;
  void reset() {
    indices.clear();
    owner=nullptr;
  }
  bool prepare(id<MTLDevice> device, size_t count) {
    if(!cellIndices) cellIndices=[device newBufferWithLength:2048*sizeof(uint32_t) options:MTLResourceStorageModeShared];
    if(blocks.length<count*sizeof(PaintBlock)) {
      reset();
      const auto capacity=std::min<size_t>(2048, count*3);
      blocks=[device newBufferWithLength:capacity*sizeof(PaintBlock) options:MTLResourceStorageModeShared];
    }
    return cellIndices && blocks;
  }
};
thread_local PaintCache paint_cache;
// The first large dab otherwise allocates and faults in tens of megabytes
// on the UI thread. The worker owns a separate cache until the future is ready.
thread_local std::future<PaintCache> pending_cache;
thread_local bool started = false;
} // namespace

void warm_metal_paint(int diameter) {
  if (started || !metal_enabled() || qgetenv("PATCHY_METAL_BRUSH")=="0" ||
      qEnvironmentVariableIsSet("PATCHY_RENDER_SINGLE_THREADED")) return;
  started = true;
  try {
    pending_cache = std::async(std::launch::async, [diameter] {
      @autoreleasepool {
        PaintCache cache;
        auto& gpu = preview();
        if (gpu.queue && paint_pipeline(gpu)) {
          // prepare reserves space for three groups of tiles. Cap speculative
          // storage at 48 MiB, including room to travel beyond the first dab.
          const auto side = std::clamp(diameter, 1, 1024) * 3 / 128 + 2;
          const auto count = std::min(336, side * side);
          if (cache.prepare(gpu.device, count))
            std::memset(cache.blocks.contents, 0, cache.blocks.length);
        }
        return cache;
      }
    });
  } catch (const std::system_error&) {
    // No worker available. Preserve the CPU path without compiling inline.
  }
}
void reset_metal_paint() {
  paint_cache.reset();
}

bool metal_paint_segment(std::span<const PaintTile> tiles, uchar* pixels, size_t stride,
                         const uchar* original, size_t original_stride, int channels,
                         QRect box, QPointF from, QPointF to, int radius,
                         std::array<uchar,4> color, bool skip_back, QRect& dirty, const void* owner, bool spaced) {
  if (!metal_enabled() || tiles.size()<48 || tiles.size()>2048 || radius<1 ||
      (channels!=4 && channels!=3) || qgetenv("PATCHY_METAL_BRUSH")=="0" ||
      qEnvironmentVariableIsSet("PATCHY_RENDER_SINGLE_THREADED")) return false;
  @autoreleasepool {
    if (!started) warm_metal_paint(2*radius);
    if (pending_cache.valid()) {
      if (pending_cache.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
      try {
        paint_cache = pending_cache.get();
      } catch (const std::exception&) {
        return false;
      }
    }
    if (!paint_cache.cellIndices) return false;
    auto& gpu=preview();
    std::unique_lock lock(gpu.mutex,std::try_to_lock);
    if (!lock || !gpu.queue) return false;
    auto pipeline=paint_pipeline(gpu);
    auto& pool=paint_cache;
    if (!pipeline || !pool.prepare(gpu.device,tiles.size())) return false;
    if (pool.owner!=owner) pool.reset();
    auto* blocks=static_cast<PaintBlock*>(pool.blocks.contents);
    auto* cellIndices=static_cast<uint32_t*>(pool.cellIndices.contents);
    const auto key=[](const PaintTile& t) { return uint64_t(uint32_t(t.x))<<32 | uint32_t(t.y); };
    const size_t capacity=pool.blocks.length/sizeof(PaintBlock);
    if (pool.indices.size()+tiles.size()>capacity) {
      auto required=pool.indices.size();
      for (const auto& tile:tiles) required+=!pool.indices.contains(key(tile));
      if (required>capacity) pool.reset();
    }
    pool.owner=owner;
    for(size_t n=0;n<tiles.size();++n) {
      const auto& tile=tiles[n];
      const auto [it,fresh]=pool.indices.try_emplace(key(tile),uint32_t(pool.indices.size()));
      cellIndices[n]=it->second;
      auto& b=blocks[cellIndices[n]];
      // A previously partial tile might need new pixels at the next sample.
      const bool complete=!fresh && b.left==0 && b.top==0 && b.right==64 && b.bottom==64;
      b.left=std::max(0,box.left()-tile.x);
      b.top=std::max(0,box.top()-tile.y);
      b.right=std::min(64,box.right()+1-tile.x);
      b.bottom=std::min(64,box.bottom()+1-tile.y);
      for(int i=0;i<64;++i) {
        b.u[i]=float(tile.x+i-from.x());
        b.v[i]=float(tile.y+i-from.y());
      }
      if (complete) continue;
      std::memcpy(b.caps,tile.state.values,sizeof(b.caps));
      const size_t width=(b.right-b.left)*channels;
      const size_t x=size_t(tile.x+int(b.left)-box.x())*channels;
      for(unsigned y=b.top;y<b.bottom;++y) {
        const size_t row=tile.y+int(y)-box.y();
        const size_t offset=(64*y+b.left)*channels;
        std::memcpy(b.source+offset,original+row*original_stride+x,width);
        std::memcpy(b.current+offset,pixels+row*stride+x,width);
      }
    }
    struct Paint {
      uint32_t channels,skipBack,r,g,b,spaced;
      float dx,dy,inv,scale,opacity;
    };
    const float dx=float(to.x()-from.x()),dy=float(to.y()-from.y());
    const float length2=dx*dx+dy*dy;
    Paint args{uint32_t(channels),uint32_t(skip_back),color[0],color[1],color[2],uint32_t(spaced),dx,dy,
               length2>0.f ? 1.f/length2 : 0.f,soft_round_scale(radius),color[3]/255.f};
    if(!gpu.run(pipeline,&args,sizeof(args),16,int(tiles.size())*16,pool.blocks,pool.cellIndices)) {
      pool.reset();
      return false;
    }
    for(size_t n=0;n<tiles.size();++n) {
      const auto& tile=tiles[n];
      const auto& b=blocks[cellIndices[n]];
      std::memcpy(tile.state.values,b.caps,sizeof(b.caps));
      tile.state.present->set();
      if (!b.x1) continue;
      const int left=tile.x+int(b.x0),top=tile.y+int(b.y0);
      dirty|=QRect(left,top,b.x1-b.x0,b.y1-b.y0);
      auto* first=pixels+size_t(top-box.top())*stride+size_t(left-box.left())*channels;
      for(unsigned y=b.y0;y<b.y1;++y) {
        std::memcpy(first+(y-b.y0)*stride,b.current+(64*y+b.x0)*channels,(b.x1-b.x0)*channels);
      }
    }
    if(gpu.trace) NSLog(@"Patchy Metal pixel stroke %d channels %zu tiles",channels,tiles.size());
    return true;
  }
}
