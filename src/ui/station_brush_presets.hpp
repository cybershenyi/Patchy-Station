#pragma once
// Presets adapted from PhotoCraft crates/paint/src/presets.rs and procedural.rs.
/*
MIT License

Copyright (c) 2026 ArtCraft Team and the PhotoCraft contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

*/
#include "ui/script_stroke.hpp"
#include <QByteArray>
#include <array>

namespace patchy::ui {
struct StationBrush {
  const char* name;
  const char* chinese;
  int size, hardness, spacing;
  int flow = 100;
  int roundness = 100;
  int mask = -1;
};

inline constexpr StationBrush station_brushes[] = {
  {"Extra Soft Round","超柔圆 · 连续",45,0,25},
  {"Hard Round","硬边圆",30,100,5},
  {"Soft Round Pressure Size","柔边圆 · 压感大小",45,0,25},
  {"Hard Round Pressure Size","硬边圆 · 压感大小",30,100,5},
  {"Soft Round Pressure Opacity","柔边圆 · 压感不透明度",45,0,25},
  {"Hard Round Pressure Opacity","硬边圆 · 压感不透明度",30,100,5},
  {"Soft Round Pressure Opacity and Flow","柔边圆 · 压感不透明度和流量",45,0,25},
  {"Hard Round Pressure Opacity and Flow","硬边圆 · 压感不透明度和流量",30,90,5},
  {"Hard Round Fine","硬边圆 · 精细",5,100,5},
  {"Soft Round Large","柔边圆 · 大号",300,0,15},
  {"Airbrush Soft","柔边喷枪",80,0,10,10},
  {"Airbrush Pressure Flow","压感流量喷枪",120,0,10,15},
  {"Calligraphy Flat","扁平书法笔",28,100,5,100,20},
  {"Hard Pencil","硬铅笔",3,100,10},
  {"Soft Pencil","软铅笔",6,60,8},
  {"Chalk","粉笔",40,100,20,100,100,0},
  {"Charcoal","炭笔",45,100,12,100,100,1},
  {"Pastel","粉彩",50,100,15,100,100,2},
  {"Wax Crayon","蜡笔",22,85,8,100,70},
  {"Dry Bristle","干鬃毛笔",50,100,4,100,100,3},
  {"Rake","排刷",60,100,3,100,100,4},
  {"Watercolor Wet Edges","水彩湿边",60,30,25},
  {"Watercolor Wash","水彩晕染",140,0,12,35},
  {"Ink Pen","钢笔",8,100,5},
  {"Oil Bristle","油画鬃毛笔",70,100,3,100,100,5},
  {"Gouache Flat","扁平水粉笔",40,90,5,100,35},
  {"Ink Wash Sponge","水墨海绵",70,100,30,60,100,6},
  {"Spatter","飞溅",60,100,60,100,100,7},
  {"Stipple","点绘",40,100,50,100,100,8},
  {"Confetti","彩纸",24,100,120,100,50},
  {"Foliage","树叶",50,100,35,100,100,9},
  {"Grass","草丛",70,100,25,100,100,10},
  {"Sparkle","星光",40,100,150,100,100,11},
  {"Sponge Texture","海绵纹理",60,100,45,100,100,12},
  {"Canvas Texture","画布纹理",50,80,25},
  {"Halftone Dots","半调网点",80,50,25},
  {"Dual Grain","双重颗粒",50,60,25},
  {"Soft Round (PCS)","柔边圆 · PCS",45,0,25}
};
// Append to keep the saved recent-brush indices stable.
inline constexpr int kPcsSoftRound = 37;

inline ScriptStroke station_stroke(int i) {
  const auto& p = station_brushes[i];
  ScriptStroke s;
  s.label = QString::fromLatin1(p.name);
  s.size = p.size;
  s.softness = 100 - p.hardness;
  s.flow = p.flow;
  s.roundness = p.roundness;
  s.pressure_size = s.pressure_opacity = false;
  // Leave the ordinary soft round on the adaptive spatial cadence.
  if (i != 0) s.spacing = p.spacing / 100.0;
  if (p.mask >= 0) {
    static const auto masks = qUncompress(QByteArray::fromBase64(
#include "station_brush_masks.inc"
    ));
    auto tip = std::make_shared<BrushTip>();
    const int n = p.mask == 6 || p.mask == 10 ? 96 : 64;
    const int offset = 4096*p.mask + 5120*((p.mask>6) + (p.mask>10));
    tip->width = tip->height = n;
    tip->default_spacing = p.spacing / 100.0;
    if (offset+n*n <= masks.size()) {
      tip->mask.assign(masks.constData()+offset, masks.constData()+offset+n*n);
      s.tip = tip;
    }
  }
  auto& d = s.dynamics;
  using C = BrushDynamicControl;
  using T = BrushTextureStyle;
  auto size = [&](double min) { d.size_control=C::PenPressure; d.minimum_diameter=min; };
  auto opacity = [&](double min) { d.opacity_control=C::PenPressure; d.minimum_opacity=min; };
  auto texture = [&](unsigned seed, double depth, double scale=1., T style=T::FineGrain) {
    d.texture_enabled=true; d.texture_seed=seed; d.texture_depth=depth;
    d.texture_scale=scale; d.texture_style=style;
  };
  auto scatter = [&](double amount,int count=1) {
    d.scatter=amount; d.count=count; d.scatter_both_axes=true;
  };
  auto color = [&](double fg, double hue, double brightness=0.) {
    d.color_dynamics_enabled=true; d.foreground_background_jitter=fg;
    d.hue_jitter=hue; d.brightness_jitter=brightness;
  };
  switch(i) {
    case 2: case 3: size(0); break;
    case 4: case 5: opacity(0); break;
    case 6: case 7: opacity(0); d.flow_control=C::PenPressure; d.minimum_flow=.2; break;
    case 10: s.airbrush=true; break;
    case 11: s.airbrush=true; d.flow_control=C::PenPressure; break;
    case 12: s.angle=45; break;
    case 14: size(.4); opacity(.15); texture(21,.8,.5); break;
    case 15: d.angle_jitter=1; d.size_jitter=.15; texture(3,.6); break;
    case 16: size(.5); d.angle_control=C::Direction; opacity(.3); texture(5,.7); d.texture_invert=true; break;
    case 17: d.angle_jitter=1; d.roundness_jitter=.3; d.minimum_roundness=.5; d.scatter=.25;
      texture(2,.55,1,T::Canvas); d.texture_invert=true; break;
    case 18: d.angle_control=C::Direction; texture(17,.9); break;
    case 19: d.angle_control=C::Direction; d.flow_control=C::Fade; d.flow_fade_steps=400; d.minimum_flow=.1; break;
    case 20: d.angle_control=C::Direction; opacity(.25); break;
    case 21: d.wet_edges=true; texture(9,.35,1.5); break;
    case 22: d.wet_edges=true; size(.35); d.flow_control=C::PenPressure; d.flow_jitter=.2; texture(13,.25,2); break;
    case 23: size(.15); s.smoothing=35; break;
    case 24: size(.6); d.angle_control=C::Direction; color(.15,0,.05); d.color_per_tip=false; texture(4,.3,1,T::Canvas); break;
    case 25: d.angle_control=C::Direction; d.flow_control=C::Fade; d.flow_fade_steps=600; d.minimum_flow=.35; break;
    case 26: d.wet_edges=true; d.angle_jitter=1; d.size_jitter=.2; break;
    case 27: d.size_jitter=.6; d.minimum_diameter=.2; d.angle_jitter=1; d.flip_x_jitter=d.flip_y_jitter=true;
      scatter(1.5,2); d.count_jitter=.5; break;
    case 28: d.angle_jitter=1; d.flip_x_jitter=true; scatter(.6); opacity(0); break;
    case 29: d.angle_jitter=1; d.size_jitter=.5; scatter(3,3); color(0,1); d.saturation_jitter=.2; d.purity=.5; break;
    case 30: d.size_jitter=.5; d.minimum_diameter=.3; d.angle_jitter=1; d.roundness_jitter=.4; d.minimum_roundness=.4;
      d.flip_y_jitter=true; scatter(1.2,2); d.count_jitter=.5; color(.6,.04,.12); break;
    case 31: size(.4); d.size_jitter=.4; d.angle_jitter=.06; d.flip_x_jitter=true; d.scatter=.3; color(.7,.03); break;
    case 32: d.size_jitter=.8; d.minimum_diameter=.15; scatter(2.5); break;
    case 33: d.angle_jitter=1; d.opacity_jitter=.3; break;
    case 34: texture(1,.7,1,T::Canvas); d.texture_invert=true; break;
    case 35: texture(1,1,1,T::Speckle); break;
    case 36: texture(23,.45,1,T::Speckle); d.dual_brush_enabled=true; d.dual_brush_size=.6; d.dual_brush_spacing=.3; break;
  }
  return s;
}
}
