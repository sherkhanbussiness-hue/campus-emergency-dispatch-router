#include "Graph.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace core {
namespace {
void validateTime(const Edge& e, double traffic) {
    if (!std::isfinite(traffic) || traffic < 1.0)
        throw std::invalid_argument("traffic must be finite and >= 1");
    const double seconds = e.lengthM / (e.speedKmh / 3.6) * traffic;
    if (!std::isfinite(seconds) || seconds <= 0.0)
        throw std::invalid_argument("travel time is out of range");
}
}

NodeId Graph::addNode(Node n) {
    if (n.code.empty() || n.name.empty())
        throw std::invalid_argument("id and name must be nonempty");
    if (nodeIndex_.contains(n.code))
        throw std::invalid_argument("duplicate node id or name: " + n.code);
    if (n.code == n.name || nodeIndex_.contains(n.name))
        throw std::invalid_argument("duplicate node name or id: " + n.name);
    if (!std::isfinite(n.pos.x) || !std::isfinite(n.pos.y))
        throw std::invalid_argument("coordinates must be finite");
    if (nodes_.size() >= kNoNode) throw std::length_error("too many nodes");

    const auto id = static_cast<NodeId>(nodes_.size());
    nodes_.push_back(std::move(n));
    adj_.emplace_back();
    nodeIndex_.insert(nodes_.back().code, id);
    nodeIndex_.insert(nodes_.back().name, id);
    return id;
}

EdgeId Graph::addRoad(Edge e, bool oneWay) {
    if (e.code.empty() || roadIndex_.contains(e.code))
        throw std::invalid_argument("empty or duplicate road id: " + e.code);
    if (e.from >= nodeCount() || e.to >= nodeCount() || e.from == e.to)
        throw std::invalid_argument("from and to must be distinct existing nodes");
    const auto a = node(e.from).pos, b = node(e.to).pos;
    const double direct = std::hypot(a.x - b.x, a.y - b.y);
    if (!std::isfinite(e.lengthM) || e.lengthM < direct) {
        std::ostringstream error;
        error << "length_m " << e.lengthM << " is shorter than straight-line " << direct;
        throw std::invalid_argument(error.str());
    }
    if (!std::isfinite(e.speedKmh) || e.speedKmh <= 0.0)
        throw std::invalid_argument("speed_kmh must be finite and > 0");
    if (e.capacity < 0) throw std::invalid_argument("capacity must be >= 0");
    validateTime(e, e.traffic);
    if (edges_.size() > kNoEdge - (oneWay ? 1u : 2u))
        throw std::length_error("too many directed edges");

    const auto id = static_cast<EdgeId>(edges_.size());
    if (e.name.empty()) e.name = e.code;
    e.twin = oneWay ? kNoEdge : id + 1;
    roadIndex_.insert(e.code, id);
    maxSpeedMps_ = std::max(maxSpeedMps_, e.speedKmh / 3.6);
    adj_[e.from].push_back(id);
    edges_.push_back(e);
    if (!oneWay) {
        std::swap(e.from, e.to);
        e.twin = id;
        adj_[e.from].push_back(id + 1);
        edges_.push_back(std::move(e));
    }
    ++version_;
    return id;
}

std::optional<NodeId> Graph::findNode(const std::string& codeOrName) const {
    if (const auto* id = nodeIndex_.find(codeOrName)) return *id;
    return std::nullopt;
}

std::optional<EdgeId> Graph::findRoad(const std::string& code) const {
    if (const auto* id = roadIndex_.find(code)) return *id;
    return std::nullopt;
}

NodeId Graph::nearestNode(Vec2 p) const {
    NodeId best = kNoNode;
    double minimum = kInf;
    for (NodeId i = 0; i < nodeCount(); ++i) {
        const Vec2 q = nodes_[i].pos;
        const double d = std::hypot(q.x - p.x, q.y - p.y);
        if (best == kNoNode || d < minimum) {
            minimum = d;
            best = i;
        }
    }
    return best;
}

EdgeState Graph::roadState(EdgeId id) const {
    const auto& e = edge(id);
    return {e.traffic, e.blocked};
}

void Graph::setRoadState(EdgeId id, EdgeState s) {
    Edge& e = edges_.at(id);
    validateTime(e, s.traffic);
    e.traffic = s.traffic;
    e.blocked = s.blocked;
    if (e.twin != kNoEdge) {
        edges_[e.twin].traffic = s.traffic;
        edges_[e.twin].blocked = s.blocked;
    }
    ++version_;
}

double Graph::travelTime(EdgeId id) const {
    const Edge& e = edge(id);
    return e.blocked ? kInf : e.lengthM / (e.speedKmh / 3.6) * e.traffic;
}
}
