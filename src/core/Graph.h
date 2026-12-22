// src/core/Graph.h
#pragma once
#include "HashMap.h"
#include "Types.h"
#include <optional>
#include <string>
#include <vector>

namespace core {

struct Node { std::string code, name, type; Vec2 pos; };

struct Edge {
    std::string code, name;
    NodeId from = kNoNode, to = kNoNode;
    EdgeId twin = kNoEdge;
    double lengthM = 0.0, speedKmh = 30.0;
    double traffic = 1.0;          // dynamic multiplier, >= 1
    int    capacity = 0;           // vehicles/hour, informational
    bool   blocked = false;
};

struct EdgeState { double traffic = 1.0; bool blocked = false; };

class Graph {
public:
    NodeId addNode(Node n);                  // throws on duplicate code or name
    EdgeId addRoad(Edge e, bool oneWay);     // returns the forward EdgeId

    std::size_t nodeCount() const { return nodes_.size(); }
    std::size_t edgeCount() const { return edges_.size(); }
    const Node& node(NodeId id) const { return nodes_.at(id); }
    const Edge& edge(EdgeId id) const { return edges_.at(id); }
    const std::vector<EdgeId>& outEdges(NodeId id) const { return adj_.at(id); }

    std::optional<NodeId> findNode(const std::string& codeOrName) const;
    std::optional<EdgeId> findRoad(const std::string& code) const;
    NodeId nearestNode(Vec2 p) const;        // kNoNode if the graph is empty

    EdgeState roadState(EdgeId id) const;
    void setRoadState(EdgeId id, EdgeState s);   // edge AND twin; bumps version

    double travelTime(EdgeId id) const;      // seconds, kInf if blocked
    double maxSpeedMps() const { return maxSpeedMps_; }
    std::uint64_t version() const { return version_; }

private:
    std::vector<Node> nodes_;
    std::vector<Edge> edges_;
    std::vector<std::vector<EdgeId>> adj_;
    HashMap<std::string, NodeId> nodeIndex_; // code and name -> id
    HashMap<std::string, EdgeId> roadIndex_;
    double maxSpeedMps_ = 0.0;
    std::uint64_t version_ = 0;
};
}
