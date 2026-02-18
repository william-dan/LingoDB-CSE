#ifndef MLIR_DIALECT_RELALG_TRANSFORMS_MATOPT_REBUILDPLAN_H
#define MLIR_DIALECT_RELALG_TRANSFORMS_MATOPT_REBUILDPLAN_H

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

class RebuildPlan{
QueryGraph& queryGraph;
Operator op;
public:
RebuildPlan() = default;
RebuildPlan(
    QueryGraph& _queryGraph,
    Operator _op
): 
    queryGraph(_queryGraph), op(_op)
    {
    }

std::shared_ptr<mlir::relalg::Plan> createInitialPlan(mlir::relalg::QueryGraph::Node& n) {
   std::string description = std::to_string(n.id);
   if (auto baseTableOp = mlir::dyn_cast_or_null<mlir::relalg::BaseTableOp>(n.op.getOperation())) {
      description = baseTableOp.getTableIdentifier().str();
   }
   auto currPlan = std::make_shared<mlir::relalg::Plan>(n.op, std::vector<std::shared_ptr<mlir::relalg::Plan>>({}), std::vector<Operator>({n.additionalPredicates}), n.rows * n.selectivity);
   currPlan->setDescription(description);
   return currPlan;
}
void rebuildAndAttachNeighbor(std::vector<std::vector<NodeSet>>& boundNodeSets){
    std::unordered_map<NodeSet, std::shared_ptr<mlir::relalg::Plan>, HashNodeSet> availablePlans;
    for (auto v : queryGraph.getNodes()) {
        availablePlans[NodeSet::single(queryGraph.numNodes, v.id)] = createInitialPlan(v);
    }
    for(const auto& boundNodeSet: boundNodeSets){
        assert(boundNodeSet.size() == 2);
        assert(queryGraph.isConnected(boundNodeSet[0], boundNodeSet[1]));
        NodeSet s;
        auto leftPlan = availablePlans[boundNodeSet[0]];
        auto rightPlan = availablePlans[boundNodeSet[1]];
        auto currPlan = Plan::joinPlans(
            boundNodeSet[0], boundNodeSet[1],
            leftPlan, rightPlan, 
            queryGraph, s);
        availablePlans[s] = currPlan;
        availablePlans.erase(boundNodeSet[0]);
        availablePlans.erase(boundNodeSet[1]);
    }
    std::vector<NodeSet> boundNodeGroups, otherNodeGroups;
    for(const auto& boundNodeSet: boundNodeSets){
        auto first = boundNodeSet.front();
        for(int i = 1; i < boundNodeSet.size(); i++){
            first |= boundNodeSet[i];
        }   
        boundNodeGroups.emplace_back(first);
    }
    for(const auto& [node, plan]: availablePlans){
        bool isBound = false;
        for(const auto& boundNodeGroup: boundNodeGroups){
            if(node == boundNodeGroup){
                isBound = true;
                break;
            }
        }
        if(!isBound) otherNodeGroups.emplace_back(node);
    }
    for(const auto& boundNodeGroup: boundNodeGroups){
        for(int i = 0; i < otherNodeGroups.size(); i++){
            if(queryGraph.isConnected(boundNodeGroup, otherNodeGroups[i])){
                NodeSet s;
                auto leftProblem = boundNodeGroup;
                auto rightProblem = otherNodeGroups[i];
                auto leftPlan = availablePlans[leftProblem];
                auto rightPlan = availablePlans[rightProblem];
                auto currPlan = Plan::joinPlans(
                    leftProblem, rightProblem,
                    leftPlan, rightPlan, 
                    queryGraph, s);
                availablePlans[s] = currPlan;
                availablePlans.erase(leftProblem);
                availablePlans.erase(rightProblem);
                std::swap(otherNodeGroups[i], otherNodeGroups.back());
                otherNodeGroups.pop_back();
                break;
            }
        }
    }
    while(availablePlans.size() > 1){
        auto first = availablePlans.begin();
        for(auto it = ++availablePlans.begin(); it != availablePlans.end(); it++){
            auto leftProblem = first->first;
            auto rightProblem = it->first;
            auto leftPlan = first->second;
            auto rightPlan = it->second;
            if(queryGraph.isConnected(leftProblem, rightProblem)){
                NodeSet s;
                auto currPlan = Plan::joinPlans(
                    leftProblem, rightProblem,
                    leftPlan, rightPlan, 
                    queryGraph, s);
                availablePlans[s] = currPlan;
                availablePlans.erase(first);
                availablePlans.erase(it);
                break;
            }
        }
    }
    auto bigPlan = *availablePlans.begin();
    auto realized = bigPlan.second->realizePlan();
    //first: collect all operators that are reachable now
    llvm::SmallVector<Operator, 4> before = op.getAllSubOperators();
    llvm::SmallPtrSet<mlir::Operation*, 8> prevUsers{op->user_begin(), op->user_end()};
    //second: collect all operators that are reachable now
    llvm::SmallVector<Operator, 4> after = realized.getAllSubOperators();

    //maybe op is now somewhere deep in the subtree -> replace all "relevant" uses with the new subtree root
    if (realized != op) {
    op->getResult(0).replaceUsesWithIf(realized->getResult(0), [prevUsers](mlir::OpOperand& operand) {
        
        return prevUsers.contains(operand.getOwner());
    });
    }
    //cleanup: make sure that all operators that are not reachable any more are cleaned up
    llvm::SmallPtrSet<mlir::Operation*, 8> afterHt;
    for (auto op : after) {
    afterHt.insert(op.getOperation());
    }
    for (auto op : before) {
    if (!afterHt.contains(op.getOperation())) {
        op->dropAllUses();
        op->dropAllReferences();
        op->remove();
        //op->destroy();
    }
    }

}
void rebuild(std::vector<std::vector<NodeSet>>& boundNodeSets){
    std::unordered_map<NodeSet, std::shared_ptr<mlir::relalg::Plan>, HashNodeSet> availablePlans;
    for (auto v : queryGraph.getNodes()) {
        availablePlans[NodeSet::single(queryGraph.numNodes, v.id)] = createInitialPlan(v);
    }
    for(const auto& boundNodeSet: boundNodeSets){
        assert(boundNodeSet.size() == 2);
        assert(queryGraph.isConnected(boundNodeSet[0], boundNodeSet[1]));
        NodeSet s;
        auto leftPlan = availablePlans[boundNodeSet[0]];
        auto rightPlan = availablePlans[boundNodeSet[1]];
        auto currPlan = Plan::joinPlans(
            boundNodeSet[0], boundNodeSet[1],
            leftPlan, rightPlan, 
            queryGraph, s);
        availablePlans[s] = currPlan;
        availablePlans.erase(boundNodeSet[0]);
        availablePlans.erase(boundNodeSet[1]);
    }
    while(availablePlans.size() > 1){
        auto first = availablePlans.begin();
        for(auto it = ++availablePlans.begin(); it != availablePlans.end(); it++){
            auto leftProblem = first->first;
            auto rightProblem = it->first;
            auto leftPlan = first->second;
            auto rightPlan = it->second;
            if(queryGraph.isConnected(leftProblem, rightProblem)){
                NodeSet s;
                auto currPlan = Plan::joinPlans(
                    leftProblem, rightProblem,
                    leftPlan, rightPlan, 
                    queryGraph, s);
                availablePlans[s] = currPlan;
                availablePlans.erase(first);
                availablePlans.erase(it);
                break;
            }
        }
    }

}

};

} // namespace mlir::relalg
#endif // MLIR_DIALECT_RELALG_TRANSFORMS_MATOPT_GRAPHMATCHER_H