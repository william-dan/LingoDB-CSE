#include "mlir/Dialect/RelAlg/IR/RelAlgOps.h"
#include "mlir/Dialect/RelAlg/Passes.h"
#include "runtime/Catalog.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/DPhyp.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/GOO.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/QueryGraphBuilder.h"
#include "mlir/Dialect/RelAlg/Transforms/MatOpt/GraphMatcher.h"
#include "mlir/Dialect/RelAlg/Transforms/MatOpt/RebuildPlan.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/utils.h"



#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/TypeSwitch.h"
#include <vector>
#include <assert.h>
#include <iostream>

namespace {
    using namespace std;
class joinCSE : public mlir::PassWrapper<joinCSE, mlir::OperationPass<mlir::func::FuncOp>> {
    virtual llvm::StringRef getArgument() const override { return "relalg-join-cse"; }
   
    public:
    joinCSE(){}
    MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(joinCSE)
    private:
    Operator root;
    mlir::relalg::QueryGraphBuilder* queryGraphBuilder = nullptr;
    llvm::SmallPtrSet<mlir::Operation*, 12> alreadyOptimized;
    bool isUnsupportedOp(mlir::Operation* op) {
        return ::llvm::TypeSwitch<mlir::Operation*, bool>(op)
            .Case<mlir::relalg::CrossProductOp, mlir::relalg::SelectionOp>(
                [&](mlir::Operation* op) {
                return false;
                })
            .Case<BinaryOperator>([&](mlir::Operation* op) {
                if (mlir::relalg::detail::isJoin(op)) {
                Operator asOperator = mlir::cast<Operator>(op);
                auto subOps = asOperator.getAllSubOperators();
                auto used = asOperator.getUsedColumns();
                return !(used.intersects(subOps[0].getAvailableColumns()) && used.intersects(subOps[1].getAvailableColumns()));
                } else {
                return true;
                }
            })
            .Default([&](auto x) {
                return true;
            });
    }

    bool isOptimizationRoot(mlir::Operation* op) {
        //reason one: used by multiple parent operators (DAG)
        auto users = op->getUsers();
        if (!users.empty() && ++users.begin() != users.end()) {
            return true;
        }
        //reason two: result of operation is accessed by non-operator
        if (llvm::any_of(op->getUsers(),
                        [](mlir::OpOperand user) { return !mlir::isa<Operator>(user.getOwner()); })) {
            return true;
        }
        return isUnsupportedOp(op);
    }
    Operator optimize(Operator op) {
        if (alreadyOptimized.count(op.getOperation())) {
            //don't do anything, subtree is already optimized
            return op;
        }
        if (isUnsupportedOp(op)) {
            //unsupported optimization -> try to optimize subtree(s) below
            auto children = op.getChildren();
            for (size_t i = 0; i < children.size(); i++) {
                children[i] = optimize(children[i]);
            }
            op.setChildren(children);
            // estimateUnsupported(op);
            alreadyOptimized.insert(op.getOperation());
            return op;

        } else {
            queryGraphBuilder = new mlir::relalg::QueryGraphBuilder(op, alreadyOptimized);
            queryGraphBuilder->generate();
            root = op;
            return op;
        }
    }
    void runOnOperation() override {
        cout << "joinCSE" << endl;
        //walk over all operators:  
        
        getOperation()->walk([&](Operator op) {
            // op.print(llvm::dbgs());
            //check if current operator is root for join order optimization
            if (isOptimizationRoot(op.getOperation())) {
               
                optimize(op);
            }
        });
        if(!queryGraphBuilder) return;
        cout << "after" << endl;
        mlir::relalg::QueryGraph& queryGraph = queryGraphBuilder->getQueryGraph();
        queryGraph.estimate();
        mlir::relalg::GraphMatcher matcher(queryGraph);
        auto equivalenceJoins = matcher.getEquivalenceEdges();
        matcher.dumpEquivalenceEdges(equivalenceJoins);
        std::vector<std::vector<mlir::relalg::NodeSet>> boundNodeSets;
        for(const auto& joinPair: equivalenceJoins){
            for(const auto& join: joinPair){
                std::vector<mlir::relalg::NodeSet> boundNodeSet;
                boundNodeSet.emplace_back(join->left);
                boundNodeSet.emplace_back(join->right);
                boundNodeSets.emplace_back(boundNodeSet);
            }
            
        }
        
        mlir::relalg::RebuildPlan rebuildPlan(queryGraph, root);
        rebuildPlan.rebuildAndAttachNeighbor(boundNodeSets);
    

        
    }
};


} // end anonymous namespace


namespace mlir {
namespace relalg {
std::unique_ptr<Pass> createjoinCSEPass() { 
    return std::make_unique<joinCSE>(); 
}
} // end namespace relalg
} // end namespace mlir