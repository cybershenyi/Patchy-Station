#include "ui/display_mip_metal.hpp"

#include "core/document.hpp"
#include "ui/stroke_pixel_map.hpp"
#include "core/pixel_tools.hpp"
#include "core/soft_round_profile.hpp"
#import <Metal/Metal.h>
#include "ui/mac_pan_surface.inc"

#include <algorithm>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif
#include <cstring>
#include <mutex>
#include <future>
#include <unordered_map>

namespace patchy::ui {
namespace {
// Same integer rounding as average_display_mip_pixel, including odd edges and
// invisible RGB. Only operate on the presentation cache, never document pixels.
constexpr char shader[] = R"metal(
#include <metal_stdlib>
using namespace metal;
kernel void halve(device const uchar4* src [[buffer(0)]],
                  device uchar4* dst [[buffer(1)]],
                  constant uint2& size [[buffer(2)]],
                  uint2 p [[thread_position_in_grid]]) {
  uint2 base = 2u * p;
  if (any(base >= size)) return;
  uint3 rgb = 0;
  uint alpha = 0, n = 0;
  for (uint y = base.y; y < min(size.y, base.y+2u); ++y) {
    for (uint x = base.x; x < min(size.x, base.x+2u); ++x) {
      uint4 c = uint4(src[y * size.x + x]);
      rgb += c.rgb * c.a;
      alpha += c.a;
      ++n;
    }
  }
  dst[p.y * ((size.x+1u)/2u) + p.x] =
      uchar4(uchar3((rgb + alpha/2u) / max(1u, alpha)), uchar((alpha+n/2u)/n));
}
// Normal over an opaque background. Zero foreground stride selects RGBA
// coverage instead of a separate mask. Reject double transparency.
kernel void masked(device const uchar* src [[buffer(0)]],
                   device uchar4* dst [[buffer(1)]],
                   constant uint4& args [[buffer(2)]],
                   device atomic_uint& rejected [[buffer(3)]],
                   uint2 p [[thread_position_in_grid]]) {
  if (any(p >= args.xy)) return;
  uint n = args.x * args.y, i = p.y * args.x + p.x;
  uint b = i * args.z, f = n * args.z + i * (args.w ? args.w : 4u);
  if ((args.z == 4 && src[b+3] != 255) || (args.w == 4 && src[f+3] != 255)) {
    atomic_store_explicit(&rejected, 1u, memory_order_relaxed);
    return;
  }
  uint m = args.w ? src[n * (args.z + args.w) + i] : src[f+3];
  uint3 bg(src[b], src[b+1], src[b+2]);
  uint3 fg(src[f], src[f+1], src[f+2]);
  dst[i] = uchar4(uchar3((bg * (255u-m) + fg * m + 127u) / 255u), 255);
}
struct PanArgs { uint sw, sh, stride, width, height, left, top, flags; float sx, sy; };
float4 pan_read(device const uchar4* src, int2 p, constant PanArgs& a) {
  p = clamp(p, int2(0), int2(a.sw-1,a.sh-1));
  float4 c = float4(src[p.y*a.stride+p.x]);
  if (a.flags & 1u) c = c.bgra;
  if (a.flags & 2u) c.rgb *= c.a / 255.f;
  return c;
}
kernel void pan_image(device const uchar4* src [[buffer(0)]], device uchar4* dst [[buffer(1)]],
                      constant PanArgs& a [[buffer(2)]], uint2 p [[thread_position_in_grid]]) {
  if(p.x >= a.width || p.y >= a.height) return;
  float2 xy = (float2(p+uint2(a.left,a.top))+.5f)*float2(a.sx,a.sy);
  float4 c;
  if(a.flags & 4u) {
    xy -= .5f;
    int2 base = int2(floor(xy));
    float2 f = fract(xy);
    c = mix(mix(pan_read(src,base,a),pan_read(src,base+int2(1,0),a),f.x),
            mix(pan_read(src,base+int2(0,1),a),pan_read(src,base+int2(1,1),a),f.x),f.y);
  } else {
    c = pan_read(src,int2(xy),a);
  }
  dst[p.y*a.width+p.x] = uchar4(round(clamp(c,0.f,255.f)));
}
struct DabArgs {
  uint width,height,tilesAcross,tileCount,offsetX,offsetY,paint,accumulate;
  float cx,cy,factor,opacity,flow,dx,dy,inverseLength2,scale;
};
kernel void soft_dab(device float* state [[buffer(0)]],
                     device uchar* result [[buffer(1)]],
                     constant DabArgs& a [[buffer(2)]],
                     uint2 p [[thread_position_in_grid]]) {
  if (p.x>=a.width || p.y>=a.height) return;
  device float* curve=state+a.tileCount*4096u;
  device uchar* original=(device uchar*)(curve+1025);
  uint pos=p.y*a.width+p.x;
  uchar old=original[pos];
  result[pos]=old;
  if (old==a.paint) return;
  float2 d=float2(p)-float2(a.cx,a.cy);
  float2 segment=float2(a.dx,a.dy);
  d-=segment*clamp(dot(d,segment)*a.inverseLength2,0.f,1.f);
  float k=dot(d,d)*a.factor;
  if(k>=1024.f) return;
  float coverage;
  if (a.accumulate) {
    coverage=mix(curve[uint(k)],curve[uint(k)+1],fract(k));
  } else {
    coverage=max(0.f,fma(-dot(d,d),a.scale,1.f));
    for (int step=0;step<4;++step) coverage*=coverage;
    float halo=(coverage*coverage)*coverage;
    float middle=halo*halo;
    coverage=fma(.6f,middle*middle,.4f*halo);
  }
  uint x=p.x+a.offsetX,y=p.y+a.offsetY;
  uint slot=((y>>6)*a.tilesAcross+(x>>6))*4096u+(y&63u)*64u+(x&63u);
  float prev=state[slot];
  float next=a.accumulate ? min(a.opacity,1.f-(1.f-prev)*(1.f-a.opacity*a.flow*coverage)) : a.opacity*coverage;
  if (next<=prev+.0005f) return;
  state[slot]=next;
  float inc=min(a.opacity,(next-prev)/max(.0005f,1.f-prev));
  result[pos]=uchar(round(float(a.paint)*inc+float(old)*(1.f-inc)));
}
)metal";

struct MetalPreview {
  std::mutex mutex;
  id<MTLDevice> device = MTLCreateSystemDefaultDevice();
  id<MTLCommandQueue> queue = nil;
  id<MTLComputePipelineState> pipeline = nil;
  id<MTLComputePipelineState> mask = nil;
  id<MTLComputePipelineState> pan = nil, dab = nil;
  id<MTLBuffer> input = nil, output = nil, rejected = nil;
  bool trace = qEnvironmentVariableIntValue("PATCHY_METAL_TRACE") == 1;
  MetalPreview() {
    if (@available(macOS 10.15, *)) {
      if (!device.hasUnifiedMemory) return;
    } else {
      return;
    }
    queue = [device newCommandQueue];
    NSError* error = nil;
    auto library = [device newLibraryWithSource:[NSString stringWithUTF8String:shader] options:nil error:&error];
    auto function = [library newFunctionWithName:@"halve"];
    if (function) pipeline = [device newComputePipelineStateWithFunction:function error:&error];
    auto translate = [library newFunctionWithName:@"pan_image"];
    if (translate) pan = [device newComputePipelineStateWithFunction:translate error:&error];
    auto brush = [library newFunctionWithName:@"soft_dab"];
    if(brush) dab = [device newComputePipelineStateWithFunction:brush error:&error];
    auto composite = [library newFunctionWithName:@"masked"];
    if (composite) mask = [device newComputePipelineStateWithFunction:composite error:&error];
    rejected = [device newBufferWithLength:sizeof(uint32_t) options:MTLResourceStorageModeShared];
    if (trace && (!pipeline || !mask)) NSLog(@"Patchy Metal preview unavailable: %@", error);
  }
  bool prepare(NSUInteger bytes) {
    if (!queue || !pipeline) return false;
    // Round up to reduce allocations as the brush footprint grows.
    const auto capacity = (bytes + 65535u) & ~NSUInteger(65535u);
    if (input.length < bytes) input = [device newBufferWithLength:capacity options:MTLResourceStorageModeShared];
    if (output.length < bytes/4) output = [device newBufferWithLength:capacity/4 options:MTLResourceStorageModeShared];
    return input && output;
  }
  bool run(id<MTLComputePipelineState> operation, const void* args, NSUInteger bytes, int width, int height,
           id<MTLBuffer> blocks=nil, id<MTLBuffer> cellIndices=nil) {
    auto command = [queue commandBuffer];
    auto encoder = [command computeCommandEncoder];
    if (!encoder) return false;
    [encoder setComputePipelineState:operation];
    [encoder setBuffer:(blocks ? blocks : input) offset:0 atIndex:0];
    [encoder setBuffer:(cellIndices ? cellIndices : output) offset:0 atIndex:1];
    [encoder setBytes:args length:bytes atIndex:2];
    if (operation == mask) [encoder setBuffer:rejected offset:0 atIndex:3];
    [encoder dispatchThreadgroups:MTLSizeMake((width+15)/16, (height+15)/16, 1)
            threadsPerThreadgroup:MTLSizeMake(16, 16, 1)];
    [encoder endEncoding];
    [command commit];
    [command waitUntilCompleted];
    return command.status == MTLCommandBufferStatusCompleted;
  }
};

MetalPreview& preview() {
  static MetalPreview gpu;
  return gpu;
}
bool metal_enabled() {
  static const bool enabled = qgetenv("PATCHY_METAL_PREVIEW") != "0";
  return enabled;
}
}  // namespace

#include "ui/metal_paint_segment.inc"
bool metal_soft_dab(StrokePixelMap<float>& caps, uchar* pixels, size_t stride,
                    QRect box, QPointF center, int radius, float opacity, float flow,
                    bool accumulate, uchar value, QRect& dirty, std::optional<QPointF> end) {
  const auto count=qint64(box.width())*box.height();
  if(!metal_enabled() || box.isEmpty() || count<160000 || count>8388608 ||
     radius<1 || opacity<=0 || flow<=0 || box.x()<0 || box.y()<0 ||
     qgetenv("PATCHY_METAL_BRUSH")=="0") return false;
  @autoreleasepool {
    auto& gpu=preview();
    if(!gpu.dab) return false;
    const int x0=box.x()&~63, y0=box.y()&~63;
    const int nx=(box.right()-x0)/64+1, ny=(box.bottom()-y0)/64+1;
    if(qint64(nx)*ny>2304) return false;
    const size_t tileBytes=4096*sizeof(float);
    const size_t grid=nx*ny*tileBytes;
    static const auto profile=[] {
      std::array<float,1025> curve{};
      for (int i=0;i<=1024;++i) curve[i]=soft_round_coverage(3.0625*i/1024.,1,100);
      return curve;
    }();
    std::lock_guard lock(gpu.mutex);
    if(!gpu.prepare(grid+sizeof(profile)+count))return false;
    caps.reserve_tiles(box.x(),box.y(),box.right()+1,box.bottom()+1);
    auto* data=static_cast<uchar*>(gpu.input.contents);
    for(int j=0;j<ny;++j)for(int i=0;i<nx;++i)
      std::memcpy(data+(j*nx+i)*tileBytes,caps.reserved_tile_entries(x0+64*i,y0+64*j).values,tileBytes);
    std::memcpy(data+grid,profile.data(),sizeof(profile));
    for(int y=0;y<box.height();++y)
      std::memcpy(data+grid+sizeof(profile)+y*box.width(),pixels+y*stride,box.width());
    struct Args {
      uint32_t width,height,tilesAcross,tileCount,offsetX,offsetY,paint,accumulate;
      float cx,cy,factor,opacity,flow,dx,dy,inverseLength2,scale;
    };
    const auto delta=end.value_or(center)-center;
    const float length2=float(QPointF::dotProduct(delta,delta));
    Args args{uint32_t(box.width()),uint32_t(box.height()),uint32_t(nx),uint32_t(nx*ny),
              uint32_t(box.x()-x0),uint32_t(box.y()-y0),value,uint32_t(accumulate),
              float(center.x()-box.x()),float(center.y()-box.y()),
              float(1024./(3.0625*radius*radius)),opacity,flow,
              float(delta.x()),float(delta.y()),length2>0.f ? 1.f/length2 : 0.f,soft_round_scale(radius)};
    if (!gpu.run(gpu.dab,&args,sizeof(args),box.width(),box.height()))return false;
    // Both alpha maps start zeroed. Materializing zero entries keeps CPU fallback
    // continuous across the threshold, including pressure changes mid-stroke.
    for(int j=0;j<ny;++j)for(int i=0;i<nx;++i) {
      auto tile=caps.reserved_tile_entries(x0+64*i,y0+64*j);
      std::memcpy(tile.values,data+(j*nx+i)*tileBytes,tileBytes);
      tile.present->set();
    }
    const auto* result=static_cast<const uchar*>(gpu.output.contents);
    for(int y=0;y<box.height();++y) {
      auto* dst=pixels+y*stride;
      const auto* src=result+y*box.width();
      int lo=0,hi=box.width();
      while(lo+64<=hi && !std::memcmp(dst+lo,src+lo,64))lo+=64;
      while(lo<hi && dst[lo]==src[lo])++lo;
      if(lo==hi)continue;
      while(hi-lo>=64 && !std::memcmp(dst+hi-64,src+hi-64,64))hi-=64;
      while(dst[hi-1]==src[hi-1])--hi;
      std::memcpy(dst+lo,src+lo,hi-lo);
      dirty|=QRect(box.x()+lo,box.y()+y,hi-lo,1);
    }
    if(gpu.trace) NSLog(@"Patchy Metal soft dab %d x %d",box.width(),box.height());
    return true;
  }
}

struct PanUpload {
  qint64 key{};
  id<MTLBuffer> data = nil;
};

QImage metal_pan_region(std::shared_ptr<PanUpload>& upload, const QImage& source,
                        QSizeF extent, QRect region, bool smooth) {
  if (!metal_enabled() || region.isEmpty() || extent.isEmpty() || source.isNull() ||
      source.sizeInBytes() > 256LL*1024*1024 || region.x()<0 || region.y()<0 ||
      qint64(region.width())*region.height()>16*1024*1024) return {};
  uint32_t flags = smooth ? 4 : 0;
  switch(source.format()) {
    case QImage::Format_RGBA8888: flags |= 3; break;
    case QImage::Format_RGBA8888_Premultiplied: flags |= 1; break;
    case QImage::Format_ARGB32_Premultiplied: case QImage::Format_RGB32: break;
    default: return {};
  }
  @autoreleasepool {
    auto& gpu=preview();
    if (!gpu.pan) return {};
    if (!upload || upload->key!=source.cacheKey()) {
      auto next=std::make_shared<PanUpload>();
      next->key=source.cacheKey();
      next->data=[gpu.device newBufferWithBytes:source.constBits() length:source.sizeInBytes()
                       options:MTLResourceStorageModeShared];
      if(!next->data) return {};
      upload=std::move(next);
    }
    struct Args { uint32_t sw,sh,stride,width,height,left,top,flags; float sx,sy; };
    const Args args{uint32_t(source.width()),uint32_t(source.height()),uint32_t(source.bytesPerLine()/4),
        uint32_t(region.width()),uint32_t(region.height()),uint32_t(region.x()),uint32_t(region.y()),flags,
        float(source.width()/extent.width()),float(source.height()/extent.height())};
    id<MTLBuffer> dst=[gpu.device newBufferWithLength:args.width*args.height*4 options:MTLResourceStorageModeShared];
    auto command=[gpu.queue commandBuffer];
    auto encoder=[command computeCommandEncoder];
    if(!dst || !encoder) return {};
    [encoder setComputePipelineState:gpu.pan];
    [encoder setBuffer:upload->data offset:0 atIndex:0];
    [encoder setBuffer:dst offset:0 atIndex:1];
    [encoder setBytes:&args length:sizeof(args) atIndex:2];
    [encoder dispatchThreadgroups:MTLSizeMake((args.width+15)/16,(args.height+15)/16,1)
           threadsPerThreadgroup:MTLSizeMake(16,16,1)];
    [encoder endEncoding];
    [command commit];
    [command waitUntilCompleted];
    if(command.status!=MTLCommandBufferStatusCompleted) return {};
    if(gpu.trace) NSLog(@"Patchy Metal pan %ux%u",args.width,args.height);
    return QImage(static_cast<const uchar*>(dst.contents),args.width,args.height,args.width*4,
                  QImage::Format_ARGB32_Premultiplied, [](void* p){ CFRelease(p); },
                  (__bridge_retained void*)dst);
  }
}

static QImage metal_normal_preview(const Document& document, QRect rect, bool painted) {
  const qint64 count = qint64(rect.width()) * rect.height();
  const auto& layers = document.layers();
  if (!metal_enabled() || rect.isEmpty() || count < 65536 || count > 4194304 || rect.width() > 1048576 ||
      layers.size() != 2 || layers.front().mask() || layers.back().mask().has_value() == painted ||
      (document.format() != PixelFormat::rgb8() && document.format() != PixelFormat::rgba8()) ||
      !QRect(0, 0, document.width(), document.height()).contains(rect)) return {};
  const auto covers = [&](Rect bounds, const PixelBuffer& pixels) {
    return bounds.x == 0 && bounds.y == 0 && bounds.width == document.width() &&
           bounds.height == document.height() && pixels.width() == bounds.width &&
           pixels.height() == bounds.height && !pixels.empty();
  };
  for (const auto& layer : layers) {
    if (layer.kind() != LayerKind::Pixel || !layer.visible() || layer.clipped() ||
        layer.blend_mode() != BlendMode::Normal || layer.opacity() != 1 || layer.fill_opacity() != 1 ||
        !layer.layer_style().empty() || layer.vector_mask() || layer.smart_filter_stack() ||
        layer.restricted_channels() || !blend_if_is_identity(layer.blend_if()) ||
        layer_knockout_setting(layer).value_or(0) || !covers(layer.bounds(), layer.pixels()) ||
        (layer.pixels().format() != PixelFormat::rgb8() && layer.pixels().format() != PixelFormat::rgba8())) return {};
  }
  if (painted && layers.back().pixels().format() != PixelFormat::rgba8()) return {};
  // On an opaque top layer the Metal stroke has already produced the
  // composite. A second upload of both layers and another fence are wasted.
  // Check every alpha, including the unaligned row tail, before taking it.
  if (painted) {
    const auto& fg = layers.back().pixels();
    const auto opaque = [&] {
      for (int y=rect.top(); y<=rect.bottom(); ++y) {
        const auto* row=fg.row(y).data()+4*rect.left();
        int x=0;
#if defined(__aarch64__)
        auto alpha=vdupq_n_u8(255);
        for (; x+16<=rect.width(); x+=16)
          alpha=vandq_u8(alpha,vld4q_u8(row+4*x).val[3]);
        if (vminvq_u8(alpha)!=255) return false;
#endif
        for (; x<rect.width(); ++x) if (row[x*4+3]!=255) return false;
      }
      return true;
    };
    if (opaque()) {
      const QImage view(fg.row(0).data(),fg.width(),fg.height(),fg.stride_bytes(),QImage::Format_RGBA8888);
      return view.copy(rect);
    }
  }
  if (!painted) {
    const auto& mask = *layers.back().mask();
    if (mask.disabled || mask.density != 255 || mask.feather != 0 || !covers(mask.bounds, mask.pixels) ||
        mask.pixels.format() != PixelFormat::gray8()) return {};
  }
  @autoreleasepool {
    auto& gpu = preview();
    std::unique_lock lock(gpu.mutex, std::try_to_lock);
    const int rows = std::min(rect.height(), 2097152 / rect.width());
    if (!lock || !gpu.mask || !gpu.rejected || !gpu.prepare(NSUInteger(rows)*rect.width()*16)) return {};
    QImage image(rect.size(), QImage::Format_RGBA8888);
    if (image.isNull()) return {};
    for (int top = rect.y(); top <= rect.bottom(); top += rows) {
      const int height = std::min(rows, rect.bottom()+1-top);
      auto* dest = static_cast<uchar*>(gpu.input.contents);
      const auto pack = [&](const PixelBuffer& pixels) {
        const auto channels = pixels.format().channels;
        const auto bytes = rect.width()*channels;
        for (int y = top; y < top + height; ++y) {
          std::memcpy(dest, pixels.row(y).data()+rect.left()*channels, bytes);
          dest += bytes;
        }
      };
      pack(layers.front().pixels());
      pack(layers.back().pixels());
      if (!painted) pack(layers.back().mask()->pixels);
      const uint32_t args[] = {uint32_t(rect.width()), uint32_t(height),
                               layers.front().pixels().format().channels, painted ? 0u : layers.back().pixels().format().channels};
      auto* invalid = static_cast<uint32_t*>(gpu.rejected.contents);
      *invalid = 0;
      if (!gpu.run(gpu.mask, args, sizeof(args), rect.width(), height) || *invalid) return {};
      std::memcpy(image.scanLine(top-rect.y()), gpu.output.contents, size_t(height)*rect.width()*4);
    }
    if (gpu.trace) NSLog(@"Patchy Metal %s %d x %d", painted ? "paint preview" : "mask", rect.width(), rect.height());
    return image;
  }
}

QImage metal_mask_preview(const Document& document, QRect rect) {
  return metal_normal_preview(document, rect, false);
}

QImage metal_paint_preview(const Document& document, QRect rect) {
  if (qgetenv("PATCHY_METAL_BRUSH") == "0" || qEnvironmentVariableIsSet("PATCHY_RENDER_SINGLE_THREADED")) return {};
  return metal_normal_preview(document, rect, true);
}

// Cover the patch with whole mip cells and upload once. Each encoder consumes
// the preceding encoder's output on the same serial queue. No per-level CPU wait.
bool try_metal_mip_chain(const QImage& source, std::vector<QImage>& levels, QRect region) {
  if (!metal_enabled() || levels.size()<2 || levels.size()>8 ||
      source.format()!=QImage::Format_RGBA8888 || !source.rect().contains(region)
      || qint64(region.width())*region.height()<98304) return false;
  const int cell=1<<levels.size();
  const QPoint origin(region.left()/cell*cell,region.top()/cell*cell);
  const int endX=std::min(source.width(),(region.right()/cell+1)*cell);
  const int endY=std::min(source.height(),(region.bottom()/cell+1)*cell);
  int w=endX-origin.x(), h=endY-origin.y();
  if (qint64(w)*h>4194304 || w<1 || h<1) return false;
  @autoreleasepool {
    auto& gpu=preview();
    std::unique_lock lock(gpu.mutex,std::try_to_lock);
    if (!lock || !gpu.pipeline) return false;
    // Store every intermediate level in the shared input arena. Different
    // encoders are ordered, and all source/destination ranges are disjoint.
    struct Slice { NSUInteger offset; int x,y,w,h; };
    Slice chain[9]={{0,origin.x(),origin.y(),w,h}};
    NSUInteger used=NSUInteger(w)*h*4;
    QSize size=source.size();
    for (size_t i=0;i<levels.size();++i) {
      const auto& level=levels[i];
      size=QSize((size.width()+1)/2,(size.height()+1)/2);
      if (level.isNull() || level.format()!=source.format() || level.size()!=size) return false;
      const auto prev=chain[i];
      used=(used+255)&~NSUInteger(255);
      chain[i+1]={used,prev.x/2,prev.y/2,(prev.w+1)/2,(prev.h+1)/2};
      used+=NSUInteger(chain[i+1].w)*chain[i+1].h*4;
    }
    if (!gpu.prepare(used)) return false;
    auto* arena=static_cast<uchar*>(gpu.input.contents);
    for(int y=0;y<h;++y)
      std::memcpy(arena+y*w*4,source.constScanLine(origin.y()+y)+4*origin.x(),w*4);
    auto command=[gpu.queue commandBuffer];
    for(size_t i=0;i<levels.size();++i) {
      const auto a=chain[i], b=chain[i+1];
      auto encoder=[command computeCommandEncoder];
      if (!encoder) return false;
      const uint32_t dims[]={uint32_t(a.w),uint32_t(a.h)};
      [encoder setComputePipelineState:gpu.pipeline];
      [encoder setBuffer:gpu.input offset:a.offset atIndex:0];
      [encoder setBuffer:gpu.input offset:b.offset atIndex:1];
      [encoder setBytes:dims length:sizeof(dims) atIndex:2];
      [encoder dispatchThreadgroups:MTLSizeMake((b.w+15)/16,(b.h+15)/16,1) threadsPerThreadgroup:MTLSizeMake(16,16,1)];
      [encoder endEncoding];
    }
    [command commit];
    [command waitUntilCompleted];
    if(command.status!=MTLCommandBufferStatusCompleted) return false;
    for(size_t i=0;i<levels.size();++i) {
      const auto b=chain[i+1];
      auto* bits=levels[i].bits();
      if(!bits) return false;
      for(int y=0;y<b.h;++y)
        std::memcpy(bits+(y+b.y)*levels[i].bytesPerLine()+b.x*4,arena+b.offset+y*b.w*4,b.w*4);
    }
    if(gpu.trace) NSLog(@"Patchy Metal chain %d x %d levels %zu",w,h,levels.size());
    return true;
  }
}

bool try_metal_display_mip(const QImage& source, QImage& target, QRect region) {
  if (!metal_enabled() || region.isEmpty() || qint64(region.width()) * region.height() < 32768 ||
      source.format() != QImage::Format_RGBA8888 || source.isNull() || target.isNull() ||
      target.format() != source.format() || !target.rect().contains(region) ||
      target.size() != QSize((source.width()+1)/2, (source.height()+1)/2)) return false;
  @autoreleasepool {
    auto& gpu = preview();
    std::unique_lock lock(gpu.mutex, std::try_to_lock);
    if (!lock) return false;
    // Use owned, bounded staging buffers rather than wrapping unaligned QImage
    // storage. Never share rows with a worker while it is mutating them.
    const int width = region.width();
    constexpr int max_pixels = 1024 * 1024;
    if (width > max_pixels) return false;
    const int rows = std::min(region.height(), max_pixels / width);
    if (!gpu.prepare(NSUInteger(width) * rows * 16)) return false;
    auto* bits = target.bits();
    if (!bits) return false;
    const int sx = region.x()*2;
    for (int y = region.y(); y <= region.bottom(); y += rows) {
      const int height = std::min(rows, region.bottom()+1-y);
      const uint32_t size[] = {uint32_t(std::min(width*2, source.width()-sx)),
                               uint32_t(std::min(height*2, source.height()-y*2))};
      const auto stride = size[0]*4u;
      auto* in = static_cast<uchar*>(gpu.input.contents);
      for (uint32_t i = 0; i < size[1]; ++i)
        std::memcpy(in+i*stride, source.constScanLine(y*2+int(i))+sx*4, stride);
      if (!gpu.run(gpu.pipeline, size, sizeof(size), width, height)) return false;
      const auto* out = static_cast<const uchar*>(gpu.output.contents);
      for (int i = 0; i < height; ++i)
        std::memcpy(bits+(y+i)*target.bytesPerLine()+region.x()*4, out+i*width*4, width*4);
    }
    if (gpu.trace) NSLog(@"Patchy Metal mip %d x %d", width, region.height());
    return true;
  }
}
}  // namespace patchy::ui
