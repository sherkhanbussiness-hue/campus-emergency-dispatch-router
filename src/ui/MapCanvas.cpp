#include "MapCanvas.h"
#include "Panels.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cfloat>
#include <string>
#include <vector>

namespace ui {
namespace {
using core::Vec2;
ImVec2 xy(Vec2 v) { return {float(v.x), float(v.y)}; }
Vec2 point(ImVec2 v) { return {v.x, v.y}; }
Vec2 along(Vec2 a, Vec2 b, double t) { return {a.x + (b.x-a.x)*t, a.y + (b.y-a.y)*t}; }
Vec2 offset(Vec2 a, double x, double y) { return {a.x + x, a.y + y}; }

ImU32 roadColor(const core::Edge& e) {
    return e.blocked ? kBlocked : e.traffic >= 2.5 ? kJam : e.traffic >= 1.5 ? kCongested : kRoad;
}

void roadLine(ImDrawList& draw, Vec2 a, Vec2 b, const core::Edge& e) {
    const double length = std::hypot(b.x-a.x, b.y-a.y);
    const auto c = roadColor(e);
    if (e.blocked) {
        const auto mid = along(a,b,0.5);
        const auto lo = point(draw.GetClipRectMin()), hi = point(draw.GetClipRectMax());
        const double radius = std::hypot(hi.x-lo.x,hi.y-lo.y);
        const double start = std::max(0.0, std::hypot(lo.x-a.x,lo.y-a.y) - radius);
        for (int dash = 0; dash * 15 * scale <= 2*radius; ++dash) {
            const double d = start + dash * 15 * scale;
            if (d >= length) break;
            draw.AddLine(xy(along(a,b,d/length)), xy(along(a,b,std::min(1.0,(d+8*scale)/length))),
                         c, 3 * scale);
        }
        for (int sign : {-1, 1})
            draw.AddLine(xy(offset(mid,-6*scale,sign*6*scale)), xy(offset(mid,6*scale,-sign*6*scale)),
                         c, 3 * scale);
    } else draw.AddLine(xy(a), xy(b), c, 3.5f * scale);
    if (e.twin == core::kNoEdge && length > 1) {
        const auto tip = along(a,b,.72);
        const auto base = along(a,b,.72 - 10*scale/length);
        const double dx = (b.y-a.y)*5*scale/length, dy = (a.x-b.x)*5*scale/length;
        draw.AddTriangleFilled(xy(tip), xy(offset(base,dx,dy)), xy(offset(base,-dx,-dy)), c);
    }
}

struct Box {
    double x, y, w, h;
    bool overlaps(const Box& b) const {
        return x < b.x+b.w && x+w > b.x && y < b.y+b.h && y+h > b.y;
    }
};

void ambulance(ImDrawList& draw, Vec2 p, const sim::Vehicle& v) {
    auto pos = [&](double x,double y){ return xy(offset(p,x*scale,y*scale)); };
    draw.AddRectFilled(pos(-14,-10),pos(14,10),kApp,4*scale);
    draw.AddRectFilled(pos(-12,-8),pos(12,8),kUnit,3*scale);
    draw.AddRectFilled(pos(6,-6),pos(10,6),kRoad,scale);
    draw.AddRectFilled(pos(-8,-2),pos(2,2),kBlocked);
    draw.AddRectFilled(pos(-5,-5),pos(-1,5),kBlocked);
    const auto size = ImGui::CalcTextSize(v.callsign.c_str());
    const auto text = offset(p,-.5*size.x,-size.y-11*scale);
    draw.AddRectFilled(xy(offset(text,-4*scale,0)),xy(offset(text,size.x+4*scale,size.y)),kPanel,2*scale);
    draw.AddText(xy(text),v.retreating ? kCongested : kUnit,v.callsign.c_str());
}
}

void MapCanvas::frame(const core::Graph& g, Vec2 size) {
    if (!g.nodeCount()) return;
    Vec2 lo = g.node(0).pos, hi = lo;
    for (core::NodeId i=1; i<g.nodeCount(); ++i) {
        const auto p=g.node(i).pos;
        lo.x=std::min(lo.x,p.x); lo.y=std::min(lo.y,p.y);
        hi.x=std::max(hi.x,p.x); hi.y=std::max(hi.y,p.y);
    }
    camera_.zoom = std::clamp(std::min((size.x-130*scale)/std::max(1.0,hi.x-lo.x),
                                        (size.y-184*scale)/std::max(1.0,hi.y-lo.y)),0.3,5.0);
    camera_.origin = {(lo.x+hi.x-size.x/camera_.zoom)*.5,
                      (lo.y+hi.y-size.y/camera_.zoom)*.5};
}

void MapCanvas::draw(sim::Simulation& sim, Trace& trace, const std::string& name) {
    ImGui::PushStyleColor(ImGuiCol_WindowBg, kApp);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0,0));
    const bool visible = ImGui::Begin("Map", nullptr, ImGuiWindowFlags_NoScrollbar |
                                         ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoCollapse);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    if (!visible) { ImGui::End(); return; }
    const auto& g = sim.graph();
    const Vec2 top = point(ImGui::GetCursorScreenPos()), size = point(ImGui::GetContentRegionAvail());
    if (size.x < 2 || size.y < 2) { ImGui::End(); return; }
    const Vec2 bottom = offset(top,size.x,size.y);
    ImGui::InvisibleButton("##canvas",xy(size),ImGuiButtonFlags_MouseButtonLeft |
                         ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
    const auto& io = ImGui::GetIO();
    const Vec2 mouse = point(io.MousePos);
    const bool hover = ImGui::IsItemHovered();
    if (fit || (autoFit_ && (size.x != lastSize_.x || size.y != lastSize_.y))) {
        frame(g,size);
        fit = false;
        autoFit_ = true;
    }
    lastSize_ = size;
    if (focus < g.nodeCount()) {
        camera_.origin = offset(g.node(focus).pos,-size.x/(2*camera_.zoom),-size.y/(2*camera_.zoom));
        focus = core::kNoNode;
        autoFit_ = false;
    }
    if (hover && io.MouseWheel != 0) {
        camera_.zoomAt(mouse,top,std::pow(1.15,io.MouseWheel));
        autoFit_ = false;
    }
    if (hover && (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(2))) {
        button_ = ImGui::IsMouseClicked(0) ? 0 : 2;
        dragging_ = false;
        startMouse_ = mouse;
        startOrigin_ = camera_.origin;
    }
    bool clicked = false;
    if (button_ >= 0) {
        const auto dx = mouse.x-startMouse_.x, dy = mouse.y-startMouse_.y;
        if (dx*dx+dy*dy > 16) dragging_ = true;
        if (hover && dragging_) {
            camera_.origin = offset(startOrigin_, -dx/camera_.zoom, -dy/camera_.zoom);
            autoFit_ = false;
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        }
        if (!ImGui::IsMouseDown(button_)) {
            clicked = hover && !dragging_ && button_ == 0;
            dragging_ = false;
            button_ = -1;
        }
    }

    std::vector<Vec2> points(g.nodeCount());
    core::NodeId over = core::kNoNode;
    core::EdgeId road = core::kNoEdge;
    double nearNode = 14*14*scale*scale, nearRoad = 8*8*scale*scale;
    for (core::NodeId i=0; i<g.nodeCount(); ++i) {
        points[i] = camera_.toScreen(g.node(i).pos,top);
        const auto d = distanceToSegment(mouse, points[i], points[i]);
        if (hover && !dragging_ && d <= nearNode) { over = i; nearNode = d; }
    }
    if (hover && !dragging_ && over == core::kNoNode) {
        for (core::EdgeId id=0; id<g.edgeCount(); ++id) {
            const auto& e = g.edge(id);
            if (e.twin < id) continue;
            const double d = distanceToSegment(mouse,points[e.from],points[e.to]);
            if (d <= nearRoad) { nearRoad=d; road=id; }
        }
    }
    if (over != core::kNoNode || road != core::kNoEdge) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (clicked && over != core::kNoNode) {
        node = over;
        edge = core::kNoEdge;
        if (tool == Tool::Incident) {
            sim.post(sim::AddIncident{node,severity,serviceS});
            showSearch = false;
        }
        if (tool == Tool::Start) { trace.from = node; showSearch = true; }
        if (tool == Tool::Goal) { trace.to = node; showSearch = true; }
        trace.update(g, 0);
    } else if (road != core::kNoEdge && (clicked || ImGui::IsMouseClicked(1))) {
        edge = road;
        node = core::kNoNode;
        auto s = g.roadState(road);
        if (!clicked) {
            if (io.KeyShift) s.traffic = s.traffic < 2 ? 2 : s.traffic < 3 ? 3 : 1;
            else s.blocked = !s.blocked;
            sim.post(sim::SetRoad{road,s});
        } else if (tool == Tool::Traffic) {
            s.traffic = traffic;
            sim.post(sim::SetRoad{road,s});
        }
    }

    auto& draw = *ImGui::GetWindowDrawList();
    draw.PushClipRect(xy(top),xy(bottom),true);
    draw.AddRectFilled(xy(top),xy(bottom),kApp);
    const double pitch = camera_.zoom*100;
    const auto zero = camera_.toScreen({},top);
    for (double x = top.x + std::fmod(zero.x-top.x,pitch); x < bottom.x; x+=pitch)
        draw.AddLine(xy({x,top.y}),xy({x,bottom.y}),kGrid);
    for (double y = top.y + std::fmod(zero.y-top.y,pitch); y < bottom.y; y+=pitch)
        draw.AddLine(xy({top.x,y}),xy({bottom.x,y}),kGrid);
    for (core::EdgeId i=0; i<g.edgeCount(); ++i) {
        const auto& e=g.edge(i);
        if (e.twin < i) continue;
        const auto a=points[e.from], b=points[e.to];
        if (i==road || i==edge) draw.AddLine(xy(a),xy(b),kBorder,10*scale);
        roadLine(draw,a,b,e);
    }

    const bool dij = trace.algorithm == 0;
    const ImU32 visited = dij ? kDijVisited : kAStarVisited;
    const ImU32 frontier = dij ? kDijFrontier : kAStarFrontier;
    const ImU32 route = trace.algorithm == 2 ? kManPath : kPath;
    if (showSearch) {
        for (std::size_t i=0; i<trace.state.size(); ++i) {
            if (trace.state[i]==2) draw.AddCircleFilled(xy(points[i]),11*scale,visited);
            if (trace.state[i]==1) draw.AddCircle(xy(points[i]),10*scale,frontier,0,2*scale);
        }
    }
    auto highlight = [&](core::EdgeId id, ImU32 c) {
        const auto& e=g.edge(id);
        draw.AddLine(xy(points[e.from]),xy(points[e.to]),c,4*scale);
    };
    if (showSearch && trace.step == trace.last())
        for (const auto i : trace.result.edges) highlight(i,route);
    auto location = [&](const sim::Vehicle& v) {
        if (v.onEdge == core::kNoEdge) return points[v.atNode];
        const auto& e = g.edge(v.onEdge);
        return along(points[e.from],points[e.to],v.progress);
    };
    sim.units().forEach([&](auto, const sim::Vehicle& v) {
        if (v.onEdge != core::kNoEdge) {
            const auto& e=g.edge(v.onEdge);
            draw.AddLine(xy(location(v)),xy(points[v.retreating ? e.from : e.to]),
                         v.retreating ? kCongested : kPath, 4*scale);
        }
        for (auto i : v.route) highlight(i,kPath);
    });

    std::vector<Box> taken;
    for (core::NodeId i=0; i<g.nodeCount(); ++i) {
        const auto p=points[i];
        const bool end = showSearch && (i==trace.from || i==trace.to);
        if (i==over || i==node) draw.AddCircle(xy(p),14*scale,kText,0,1.5f*scale);
        draw.AddCircleFilled(xy(p),7*scale,kApp);
        draw.AddCircleFilled(xy(p),(end ? 5.5f : 4.0f)*scale,end ? route : kNode);
        taken.push_back({p.x-11*scale,p.y-11*scale,22*scale,22*scale});
    }
    sim.units().forEach([&](auto,const sim::Vehicle& v) {
        auto p=location(v);
        taken.push_back({p.x-31*scale,p.y-30*scale,62*scale,40*scale});
    });
    auto freeBox = [&](const Box& b) {
        if (b.x < top.x || b.y < top.y || b.x+b.w > bottom.x || b.y+b.h > bottom.y) return false;
        for (const auto& box : taken) if (box.overlaps(b)) return false;
        return true;
    };
    struct Marker { Vec2 pos; std::string label; };
    std::vector<Marker> markers;
    sim.incidents().forEach([&](auto id,const sim::Incident& i) {
        if (i.resolved) return;
        const auto n = points[i.node];
        const auto label = "#" + std::to_string(id);
        const double w = ImGui::CalcTextSize(label.c_str()).x + 23*scale;
        const double h = 21*scale;
        Box spot{n.x+8*scale,n.y-29*scale,w,h};
        for (int row=0; row<8; ++row) {
            const double side = row%2 ? 1 : -1;
            spot.y = n.y + side*(19*scale + (row/2)*h) - h*.5;
            spot.x = n.x + 8*scale;
            if (freeBox(spot)) break;
            spot.x = n.x - w - 8*scale;
            if (freeBox(spot)) break;
        }
        taken.push_back(spot);
        markers.push_back({{spot.x+10*scale,spot.y+h/2},label});
    });
    // Try both sides of a landmark before moving a label over a neighbouring road.
    for (core::NodeId i=0; i<g.nodeCount(); ++i) {
        const auto p=points[i];
        if (p.x<top.x || p.y<top.y || p.x>bottom.x || p.y>bottom.y) continue;
        const auto& text = g.node(i).name;
        auto dim = ImGui::CalcTextSize(text.c_str());
        const double w = dim.x+6*scale, h=dim.y+2*scale, gap=14*scale;
        const Box choices[] = {
            {p.x-w/2,p.y+gap,w,h}, {p.x-w/2,p.y-h-gap,w,h},
            {p.x+gap,p.y-h/2,w,h}, {p.x-gap-w,p.y-h/2,w,h},
            {p.x+gap,p.y+gap,w,h}, {p.x-w-gap,p.y+gap,w,h},
            {p.x+gap,p.y-h-gap,w,h}, {p.x-w-gap,p.y-h-gap,w,h},
            {p.x-w/2,p.y+gap+h,w,h}, {p.x-w/2,p.y-gap-2*h,w,h}
        };
        Box b = choices[0];
        double best = core::kInf;
        for (auto test : choices) {
            test.x=std::clamp(test.x,top.x,std::max(top.x,bottom.x-w));
            if (!freeBox(test)) continue;
            double score = std::hypot(test.x+w/2-p.x,test.y+h/2-p.y);
            for (core::EdgeId e=0; e<g.edgeCount(); ++e) {
                const auto& link=g.edge(e);
                if (link.twin < e) continue;
                for (double f : {.08,.3,.5,.7,.92}) {
                    if (distanceToSegment({test.x+w*f,test.y+h/2},points[link.from],points[link.to]) < h*h*.36)
                        score += 23*scale;
                }
            }
            if (score < best) { b=test; best=score; }
        }
        taken.push_back(b);
        draw.AddRectFilled(xy({b.x,b.y}),xy({b.x+w,b.y+h}),kApp,3*scale);
        draw.AddText(xy({b.x+3*scale,b.y+scale}),i==node ? kUnit : kText,text.c_str());
    }
    const float fontSize=13*scale;
    for (core::EdgeId i=0; i<g.edgeCount(); ++i) {
        const auto& e=g.edge(i);
        if (e.twin < i) continue;
        const auto a=points[e.from], b=points[e.to];
        const auto& text = camera_.zoom > 1.6 && e.name != e.code ? e.name : e.code;
        const auto dim=numbers->CalcTextSizeA(fontSize,FLT_MAX,0,text.c_str());
        const double w=dim.x+4*scale, h=dim.y+2*scale;
        Box box{};
        bool placed=false;
        for (double t : {.5,.38,.62,.25,.75}) {
            const auto p=along(a,b,t);
            for (double sign : {-1.0,1.0}) {
                const bool horizontal = std::abs(b.x-a.x)>std::abs(b.y-a.y);
                const double dx=horizontal ? 0 : sign*(w/2+5*scale);
                const double dy=horizontal ? sign*(h/2+5*scale) : 0;
                box={p.x-w/2+dx,p.y-h/2+dy,w,h};
                if (freeBox(box)) { placed=true; break; }
            }
            if (placed) break;
        }
        if (!placed && (a.x+b.x < 2*top.x || a.x+b.x > 2*bottom.x ||
                         a.y+b.y < 2*top.y || a.y+b.y > 2*bottom.y)) continue;
        if (!placed) {
            const auto p=along(a,b,.5);
            box={p.x-w/2,p.y-h-5*scale,w,h};
        }
        taken.push_back(box);
        draw.AddRectFilled(xy({box.x,box.y}),xy({box.x+w,box.y+h}),kApp,2*scale);
        draw.AddText(numbers,fontSize,xy({box.x+2*scale,box.y+scale}),
                     e.blocked || e.traffic>=1.5 ? roadColor(e) : kDim,text.c_str());
    }

    for (const auto& marker : markers) {
        const auto p = marker.pos;
        draw.AddTriangleFilled(xy(offset(p,0,-9*scale)),xy(offset(p,-9*scale,7*scale)),
                               xy(offset(p,9*scale,7*scale)),kIncident);
        draw.AddText(xy(offset(p,10*scale,-11*scale)),kIncident,marker.label.c_str());
    }
    sim.units().forEach([&](auto, const sim::Vehicle& v) { ambulance(draw,location(v),v); });

    if (size.y > 135*scale) {
        ImGui::PushFont(heading);
        draw.AddText(xy(offset(top,17*scale,14*scale)), kText, name.c_str());
        ImGui::PopFont();
        char zoom[64];
        std::snprintf(zoom,sizeof zoom,"%.2fx",camera_.zoom);
        draw.AddText(numbers,16*scale,xy({bottom.x-66*scale,top.y+14*scale}),kDim,zoom);
        if (size.x>355*scale) {
            const auto y=bottom.y-21*scale;
            double x=top.x+21*scale;
            auto key = [&](ImU32 c,const char* label,bool hollow) {
                if (hollow) draw.AddCircle(xy({x,y}),5*scale,c,0,1.8f*scale);
                else draw.AddCircleFilled(xy({x,y}),5*scale,c);
                draw.AddText(xy({x+11*scale,y-ImGui::GetFontSize()/2}),kDim,label);
                x+=ImGui::CalcTextSize(label).x+34*scale;
            };
            if (showSearch) {
                key(visited,"Visited",false);
                key(frontier,"Frontier",true);
                key(route,"Route",false);
            } else {
                key(kPath,"Route",false);
                key(kIncident,"Incident",false);
            }
            key(kBlocked,"Blocked",false);
        }
    }
    draw.PopClipRect();
    if (over != core::kNoNode) {
        const auto& n=g.node(over);
        ImGui::BeginTooltip();
        ImGui::Text("%s  %s",n.code.c_str(),n.name.c_str());
        ImGui::TextDisabled("%s   (%.0f, %.0f) m",n.type.c_str(),n.pos.x,n.pos.y);
        sim.incidents().forEach([&](auto id,const sim::Incident& i) {
            if (!i.resolved && i.node==over) ImGui::Text("#%u  Severity %d",id,i.severity);
        });
        ImGui::EndTooltip();
    } else if (road != core::kNoEdge) {
        const auto& e=g.edge(road);
        ImGui::BeginTooltip();
        ImGui::Text("%s  %s",e.code.c_str(),e.name.c_str());
        ImGui::Text("%.0f m   %.0f km/h   %.1fx",e.lengthM,e.speedKmh,e.traffic);
        if (e.blocked) ImGui::TextColored(color(kBlocked),"Blocked");
        else ImGui::Text("%.1f s",g.travelTime(road));
        ImGui::EndTooltip();
    }
    ImGui::End();
}
}
