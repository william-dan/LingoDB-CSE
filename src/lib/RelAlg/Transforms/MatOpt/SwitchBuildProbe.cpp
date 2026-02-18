#include "mlir/Dialect/RelAlg/IR/RelAlgOps.h"
#include "mlir/Dialect/SubOperator/SubOperatorDialect.h"
#include "mlir/Dialect/SubOperator/SubOperatorOps.h"


#include "mlir/Dialect/RelAlg/Passes.h"
#include "runtime/Catalog.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/DPhyp.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/GOO.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/QueryGraphBuilder.h"
#include "mlir/Transforms/GreedyPatternRewriteDriver.h"


#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/TypeSwitch.h"
#include <vector>
#include <assert.h>
#include <iostream>

namespace {
using namespace std;

class SwitchBuildProbe : public mlir::PassWrapper<SwitchBuildProbe, mlir::OperationPass<mlir::func::FuncOp>> {
    virtual llvm::StringRef getArgument() const override { return "relalg-switch-build-probe"; }
    public:
    SwitchBuildProbe(){}
    MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(SwitchBuildProbe)
    private:
    bool validSearch = true;
    void recursiveSearch(mlir::Operation* op, unordered_set<mlir::tuples::Column*>& sharedColumns) {
        if(!op->getNumOperands()){
            auto baseTableOp = mlir::dyn_cast_or_null<mlir::relalg::BaseTableOp>(op);
            if(!baseTableOp){
                validSearch = false;
                return;
            }
            for(const auto& col: baseTableOp.getColumns()){
                auto def = col.getValue().cast<mlir::tuples::ColumnDefAttr>();
                sharedColumns.emplace(def.getColumnPtr().get());
            }
            return;
        }
        for(const auto& operand: op->getOperands()){
            recursiveSearch(operand.getDefiningOp(), sharedColumns);
        }


    }
    void runOnOperation() override {
        cout << "SwitchBuildProbe" << endl;
        unordered_set<mlir::tuples::Column*> sharedColumns;
        getOperation().walk([&](mlir::relalg::TmpOp op){
            recursiveSearch(op.getOperation(), sharedColumns);
        });
        if(!validSearch) return;
        getOperation().walk([&](mlir::relalg::InnerJoinOp op){
            auto leftArray = op->getAttr("leftHash").cast<mlir::ArrayAttr>();
            assert(leftArray.size() == 1);
            auto leftHash = (*leftArray.begin()).cast<mlir::tuples::ColumnRefAttr>();
            auto rightArray = op->getAttr("rightHash").cast<mlir::ArrayAttr>();
            assert(rightArray.size() == 1);
            auto rightHash = (*rightArray.begin()).cast<mlir::tuples::ColumnRefAttr>();

            if(sharedColumns.contains(rightHash.getColumnPtr().get())){
                swap(rightHash, leftHash);
            }
        });
        cout << "SwitchBuildProbe finished" << endl;

    }
};


} // end anonymous namespace


namespace mlir {
namespace relalg {
std::unique_ptr<Pass> createSwitchBuildProbePass() { 
    return std::make_unique<SwitchBuildProbe>(); 
}
} // end namespace relalg
} // end namespace mlir