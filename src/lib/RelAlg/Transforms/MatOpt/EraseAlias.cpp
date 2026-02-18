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
class FixMaterializeOp: public mlir::OpRewritePattern<mlir::relalg::MaterializeOp> {
    std::unordered_map<std::string, const mlir::tuples::Column*>& translateContext;

    
    public:
    /// We register this pattern to match every toy.transpose in the IR.
    /// The "benefit" is used by the framework to order the patterns and process
    /// them in order of profitability.
    FixMaterializeOp(
        mlir::MLIRContext *context, 
        std::unordered_map<std::string, const mlir::tuples::Column*>& _translateContext
    ): 
    OpRewritePattern<mlir::relalg::MaterializeOp>(context, /*benefit=*/1),
    translateContext(_translateContext)
    {
        std::cout << "FixMaterializeOp constructed" << std::endl;
        for(const auto& [name, col]: translateContext){
            cout<<name<<endl;
        }
    }

    /// This method is attempting to match a pattern and rewrite it. The rewriter
    /// argument is the orchestrator of the sequence of rewrites. It is expected
    /// to interact with it to perform any changes to the IR from here.
    mlir::LogicalResult
    matchAndRewrite(mlir::relalg::MaterializeOp op,
                    mlir::PatternRewriter &rewriter) const override {
        std::vector<mlir::Attribute> attrs;
        std::vector<mlir::Attribute> names;
        std::vector<mlir::Attribute> colMemberNames;
        std::vector<mlir::Attribute> colTypes;
        std::cout << "matchAndRewrite started" << std::endl;
        // op.dump();
        auto& attrManager = getContext()->getLoadedDialect<mlir::tuples::TupleStreamDialect>()->getColumnManager();
        auto& memberManager = getContext()->getLoadedDialect<mlir::subop::SubOperatorDialect>()->getMemberManager();
        
        auto cols = op.getCols();
        auto columns = op.getColumns();
        assert(cols.size() == columns.size() && "cols size != columns size");
        bool changed = false;
        for(int i = 0; i < cols.size(); i++){
            // cout << i << endl;
            auto column = mlir::dyn_cast_or_null<mlir::StringAttr>(columns[i]);
            auto colRef = mlir::dyn_cast_or_null<mlir::tuples::ColumnRefAttr>(cols[i]);
            assert(column);
            assert(colRef);
            auto key = colRef.getName().getRootReference().str() + "." + colRef.getName().getLeafReference().str();
            if(translateContext.find(key) != translateContext.end()){
                attrs.emplace_back(attrManager.createRef(translateContext[key]));
                colTypes.emplace_back(mlir::TypeAttr::get(translateContext[key]->type));
                changed = true;
            }else{
                attrs.emplace_back(colRef);
                colTypes.emplace_back(mlir::TypeAttr::get(colRef.getColumn().type));
            }
            names.emplace_back(columns[i]);

            colMemberNames.emplace_back(rewriter.getStringAttr(memberManager.getUniqueMember(column.str())));
            
        }
        // for(const auto& attr: attrs) {
        //     attr.dump();
        // }
        if(!changed) return mlir::failure();
        auto resultTableType = mlir::subop::ResultTableType::get(getContext(), mlir::subop::StateMembersAttr::get(getContext(), rewriter.getArrayAttr(colMemberNames), rewriter.getArrayAttr(colTypes)));

        // std::cout << "before replaceOpWithNewOp" << std::endl;
        rewriter.replaceOpWithNewOp<mlir::relalg::MaterializeOp>(
            op, 
            resultTableType, 
            op.getRel(), 
            rewriter.getArrayAttr(attrs), 
            rewriter.getArrayAttr(names)
        );
        return mlir::success();
    }
};

class EraseAlias : public mlir::PassWrapper<EraseAlias, mlir::OperationPass<mlir::func::FuncOp>> {
    virtual llvm::StringRef getArgument() const override { return "relalg-erase-alias"; }
    public:
    EraseAlias(){}
    MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(EraseAlias)
    private:
    
    void runOnOperation() override {
        cout << "EraseAlias" << endl;
        unordered_map<string,string> nameMap;
        auto& columnManager = getContext().getLoadedDialect<mlir::tuples::TupleStreamDialect>()->getColumnManager();
        std::unordered_map<std::string, const mlir::tuples::Column*> columnContext;
        mlir::OpBuilder builder(&getContext());
        //walk over all operators:
        getOperation()->walk([&](mlir::relalg::BaseTableOp op) {
            auto cols = op.getColumns();
            vector<mlir::NamedAttribute> dict;
            // builder.getDictionaryAttr()
            for(const auto& col: cols){
                auto def = col.getValue().cast<mlir::tuples::ColumnDefAttr>();
                auto name = op.getTableIdentifier().str();
                auto alias = def.getName().getRootReference().str();
                
                auto colName = def.getName().getLeafReference().str();
                auto newCol = columnManager.createDef(name, colName);
                newCol.getColumn().type = def.getColumn().type;
                auto newAttr = builder.getNamedAttr(col.getName(),newCol);
                if(name != alias){
                    dict.emplace_back(newAttr);
                    nameMap[alias] = name;
                    columnContext[alias+"."+colName] = newCol.getColumnPtr().get();
                    
                }
            }
            if(dict.size())
                op.setColumnsAttr(builder.getDictionaryAttr(dict));
        });
        if(columnContext.empty()) return;
        getOperation()->walk([&](mlir::tuples::GetColumnOp op) {
            auto cols = op.getAttrAttr();
            auto key = cols.getName().getRootReference().str() + "." + 
                cols.getName().getLeafReference().str();
            if(columnContext.find(key) != columnContext.end()){
                op.setAttrAttr(columnManager.createRef(columnContext[key]));
            }
        });
        getOperation().dump();
        mlir::RewritePatternSet patternsPhase1(&getContext());
        patternsPhase1.insert<FixMaterializeOp>(&getContext(), columnContext);
        if (mlir::applyPatternsAndFoldGreedily(getOperation().getRegion(), std::move(patternsPhase1)).failed()) {
            signalPassFailure();
        }
    }
};


} // end anonymous namespace


namespace mlir {
namespace relalg {
std::unique_ptr<Pass> createEraseAliasPass() { 
    return std::make_unique<EraseAlias>(); 
}
} // end namespace relalg
} // end namespace mlir