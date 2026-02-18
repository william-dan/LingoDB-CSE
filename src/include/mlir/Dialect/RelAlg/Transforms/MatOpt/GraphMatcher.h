#ifndef MLIR_DIALECT_RELALG_TRANSFORMS_MATOPT_GRAPHMATCHER_H
#define MLIR_DIALECT_RELALG_TRANSFORMS_MATOPT_GRAPHMATCHER_H

#include "mlir/Dialect/RelAlg/Transforms/queryopt/QueryGraph.h"
#include "mlir/Dialect/RelAlg/IR/RelAlgOps.h"
#include "frontend/SQL/Parser.h"
#include <llvm/ADT/SmallBitVector.h>
#include <llvm/ADT/SmallVector.h>
#include <bitset>
#include <memory>
#include <assert.h>
#include <iostream>

namespace mlir::relalg {
using std::cout, std::endl;

class GraphMatcher{

public:
GraphMatcher() = default;
GraphMatcher(
    QueryGraph& _queryGraph
): 
    queryGraph(_queryGraph)
    {}
bool singleEdgeMatch(QueryGraph::JoinEdge& joinEdge, QueryGraph& targetGraph) {
    auto targetJoins = targetGraph.getJoinEdges();
    assert(targetJoins.size() == 1 && "targetJoins size > 1");
    // check conditions
    auto theOnlyJoin = targetJoins.front();
    return edgeCompare(theOnlyJoin, joinEdge);
}

bool subGraphMatch(QueryGraph& targetGraph) {
    std::cerr << "subGraphMatch not implemented yet" << std::endl;
}

void dumpEquivalenceEdges(std::vector<std::vector<QueryGraph::JoinEdge*>>& edges){
    std::cout << "dumpEquivalenceEdges" << std::endl;
    for(const auto& equal: edges){
        std::cout << "[" << std::endl;
        for(const auto& join: equal){
            assert(join);
            
            join->op.dump();
        }
        std::cout << "]" << std::endl;
    }
    std::cout << "dumpEquivalenceEdges over" << std::endl;

}
std::vector<std::vector<QueryGraph::JoinEdge*>> getEquivalenceEdges(){
    std::vector<std::vector<QueryGraph::JoinEdge*>> ret;
    auto& edgesFromGraph = queryGraph.getJoinEdges();
    std::vector<QueryGraph::JoinEdge*> edges;
    for(int i = 0; i < edgesFromGraph.size(); i++){
        edges.emplace_back(&edgesFromGraph[i]);
    }
    for(int i = 0; i < edges.size(); i++){
        std::vector<QueryGraph::JoinEdge*> equivalence;
        equivalence.emplace_back(edges[i]);
        for(int j = i+1; j < edges.size();){
            if(edgeCompare(*edges[i], *edges[j])){
                equivalence.emplace_back(edges[j]);
                std::swap(edges[j], edges.back());
                edges.pop_back();
            }else{
                j++;
            }
        }
        if(equivalence.size() > 1) ret.emplace_back(equivalence);

    }
    resolveOverlapConlicts(ret);
    return ret;
}

void resolveOverlapConlicts(std::vector<std::vector<QueryGraph::JoinEdge*>>& edges){
    std::unordered_map<NodeSet, std::vector<QueryGraph::JoinEdge*>, HashNodeSet> node2Edge;
    for(const auto& edgePair: edges){
        for(const auto& edge: edgePair){
            node2Edge[edge->left].emplace_back(edge);
            node2Edge[edge->right].emplace_back(edge);
        }
    }
    int overlapNum = 0;
    for(const auto& [node, edgeGroup]: node2Edge){
        if(edgeGroup.size() > 1) overlapNum++;
    }
    std::vector<QueryGraph::JoinEdge*> toBeErased;

    while(overlapNum){
        NodeSet firstNode;
        QueryGraph::JoinEdge* firstEdge;
        for(auto& [node, edgeGroup]: node2Edge){
            if(edgeGroup.size() > 1){
                firstNode = node;
                firstEdge = edgeGroup.back();
                edgeGroup.pop_back();
                break;
            }
        }
        toBeErased.emplace_back(firstEdge);
        NodeSet anotherNode;
        if(firstEdge->left == firstNode){
            anotherNode = firstEdge->right; 
        }else{
            anotherNode = firstEdge->left;
        }
        auto anotherEdgeGroup = node2Edge[anotherNode];
        for(int i = 0; i < anotherEdgeGroup.size(); i++){
            if(anotherEdgeGroup[i] == firstEdge){
                std::swap(anotherEdgeGroup[i], anotherEdgeGroup.back());
                anotherEdgeGroup.pop_back();
                if(anotherEdgeGroup.size() == 1) overlapNum--;
                break;
            }
        }
    }
    // for(const auto& erased: toBeErased){
    //     erased->op.dump();
    // }
    for(auto& edgePair: edges){
        for(int i = 0; i < edgePair.size(); ){
            bool isErased = false;
            for(const auto& erased: toBeErased){
                if(edgePair[i] == erased){
                    std::swap(edgePair[i], edgePair.back());
                    edgePair.pop_back();
                    isErased = true;
                    break;
                }
            }
            if(!isErased) i++;
        }
    }
}

std::pair<std::string, std::string> getJoinAlias(QueryGraph::JoinEdge& joinEdge) {
    auto selection = mlir::cast<PredicateOperator>(joinEdge.op.getOperation());
    auto returnOp = mlir::cast<mlir::tuples::ReturnOp>(selection.getPredicateBlock().getTerminator());
    if (returnOp.getResults().empty()) return {};
    mlir::Value v = returnOp.getResults()[0];
    if (auto cmpOp = mlir::dyn_cast_or_null<mlir::db::CmpOp>(v.getDefiningOp())) {
        if (!cmpOp.isEqualityPred(true)) return {};
        if (auto leftColref = mlir::dyn_cast_or_null<mlir::tuples::GetColumnOp>(cmpOp.getLeft().getDefiningOp())) {
            if (auto rightColref = mlir::dyn_cast_or_null<mlir::tuples::GetColumnOp>(cmpOp.getRight().getDefiningOp())) {
                auto joinLHSTableAlias = leftColref.getAttr().getName().getRootReference().str();
                auto joinRHSTableAlias = rightColref.getAttr().getName().getRootReference().str();
                return std::make_pair(joinLHSTableAlias, joinRHSTableAlias);
            }
        }
    }
    return {};
}

QueryGraph& queryGraph;





private:
std::vector<std::string> getTableNames(NodeSet ns){
    std::vector<std::string> ret;
    for(const auto& v : ns){
        if (v >= queryGraph.nodes.size()) {
            //pseudo node
            continue;
        }
        auto& n = queryGraph.nodes[v];
        auto baseTableOp = mlir::dyn_cast_or_null<mlir::relalg::BaseTableOp>(n.op.getOperation());
        assert(baseTableOp);
        ret.emplace_back(baseTableOp.getTableIdentifier().str());
        
    }
    return ret;
}
std::pair<std::string,std::string> getJoinNames(QueryGraph::JoinEdge& join){
    auto joinLHSTableNames = getTableNames(join.left);
    auto joinRHSTableNames = getTableNames(join.right);
    assert(joinLHSTableNames.size() == 1);
    assert(joinRHSTableNames.size() == 1);
    return std::make_pair(joinLHSTableNames[0], joinRHSTableNames[0]);
}
bool cmpJoinNames(std::pair<std::string,std::string> a, std::pair<std::string,std::string> b){
    cout << a.first << "\t" << a.second << endl;
    cout << b.first << "\t" << b.second << endl;

    if(a.first == b.first && a.second == b.second) return true;
    else if(a.first == b.second && a.second == b.first) return true;
    else return false;
}
bool cmpJoinTables(QueryGraph::JoinEdge& targetJoin, QueryGraph::JoinEdge& srcJoin){
    return cmpJoinNames(getJoinNames(targetJoin), getJoinNames(srcJoin));
}
bool edgeCompare(QueryGraph::JoinEdge& targetJoin, QueryGraph::JoinEdge& srcJoin) {
    auto targetEquality = getEquality(mlir::cast<PredicateOperator>(targetJoin.op.getOperation()));
    auto srcEquality = getEquality(mlir::cast<PredicateOperator>(srcJoin.op.getOperation()));
    assert(targetEquality.has_value() && srcEquality.has_value() && "Join Equality doesn't have values");
    // targetEquality.value().first.dump();
    // targetEquality.value().second.dump();
    // srcEquality.value().first.dump();
    // srcEquality.value().second.dump();
    if(!cmpJoinTables(targetJoin,srcJoin)) return false;
    

    auto targetSym1 = targetEquality.value().first.getName();
    auto targetSym2 = targetEquality.value().second.getName();
    auto srcSym1 = srcEquality.value().first.getName();
    auto srcSym2 = srcEquality.value().second.getName();
    cout << srcSym1.getLeafReference().str() << endl;
    cout << targetSym1.getLeafReference().str() << endl;
    cout << targetSym2.getLeafReference().str() << endl;
    cout << srcSym2.getLeafReference().str() << endl;
    
    auto ret = targetSym1.getLeafReference().str() == srcSym1.getLeafReference().str()
        &&  targetSym2.getLeafReference().str() == srcSym2.getLeafReference().str();
    // std::cout << ret << std::endl;
    
    return ret;
}

std::optional<std::pair<mlir::tuples::ColumnRefAttr,mlir::tuples::ColumnRefAttr>> getEquality(PredicateOperator selection) {
    auto returnOp = mlir::cast<mlir::tuples::ReturnOp>(selection.getPredicateBlock().getTerminator());
      if (returnOp.getResults().empty()) return {};
      mlir::Value v = returnOp.getResults()[0];
      if (auto cmpOp = mlir::dyn_cast_or_null<mlir::db::CmpOp>(v.getDefiningOp())) {
         if (!cmpOp.isEqualityPred(true)) return {};
         if (auto leftColref = mlir::dyn_cast_or_null<mlir::tuples::GetColumnOp>(cmpOp.getLeft().getDefiningOp())) {
            if (auto rightColref = mlir::dyn_cast_or_null<mlir::tuples::GetColumnOp>(cmpOp.getRight().getDefiningOp())) {
               return std::make_pair<mlir::tuples::ColumnRefAttr, mlir::tuples::ColumnRefAttr>(leftColref.getAttr(), rightColref.getAttr());
            }
         }
      }
      return {};
}


};

} // namespace mlir::relalg
#endif // MLIR_DIALECT_RELALG_TRANSFORMS_MATOPT_GRAPHMATCHER_H