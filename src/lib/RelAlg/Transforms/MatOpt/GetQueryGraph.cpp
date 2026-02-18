#include "mlir/Dialect/RelAlg/IR/RelAlgOps.h"
#include "mlir/Dialect/RelAlg/Passes.h"
#include "runtime/Catalog.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/DPhyp.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/GOO.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/QueryGraphBuilder.h"

#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/TypeSwitch.h"
#include <vector>
#include <assert.h>
#include <iostream>

namespace {
class GetQueryGraph : public mlir::PassWrapper<GetQueryGraph, mlir::OperationPass<mlir::func::FuncOp>> {
    virtual llvm::StringRef getArgument() const override { return "relalg-get-query-graph"; }
    // runtime::Catalog& catalog;
    std::shared_ptr<mlir::relalg::QueryGraph> qG;
    public:
    GetQueryGraph(std::shared_ptr<mlir::relalg::QueryGraph>& _qG):
        qG(_qG){}
    MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(GetQueryGraph)
    private:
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
            // std::cout << "isOptimizationRoot Pass" << std::endl;
            mlir::relalg::QueryGraphBuilder queryGraphBuilder(op, alreadyOptimized);
            queryGraphBuilder.generate();
            mlir::relalg::QueryGraph& queryGraph = queryGraphBuilder.getQueryGraph();
            queryGraph.estimate();
            // queryGraph.dump();
            // std::cout << std::endl;
            *qG = queryGraph;
            return op;
        }
    }
    void runOnOperation() override {
        //walk over all operators:
        getOperation()->walk([&](Operator op) {
            op.print(llvm::dbgs());
            //check if current operator is root for join order optimization
            if (isOptimizationRoot(op.getOperation())) {
                // std::cout << "isOptimizationRoot" << std::endl;
                // std::cout << std::endl;
                //if so: optimize subtree
                optimize(op);
            }
        });
        
    }
};


} // end anonymous namespace


namespace mlir {
namespace relalg {
std::unique_ptr<Pass> createGetQueryGraphPass(std::shared_ptr<mlir::relalg::QueryGraph>& qGraph) { 
    return std::make_unique<GetQueryGraph>(qGraph); 
}
} // end namespace relalg
} // end namespace mlir