#include "llvm/ADT/TypeSwitch.h"
#include "llvm/Support/Debug.h"

#include "mlir/Dialect/DB/IR/DBOps.h"
#include "mlir/Dialect/SubOperator/SubOperatorOps.h"
#include "mlir/Dialect/SubOperator/Transforms/Passes.h"
#include "mlir/Dialect/TupleStream/TupleStreamOps.h"
#include "mlir/Dialect/util/UtilOps.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Transforms/GreedyPatternRewriteDriver.h"
#include <unordered_set>
#include <iostream>

namespace {
using namespace std;
class Context{
    public:
    mlir::subop::GenericCreateOp createOp = nullptr;
    mlir::subop::InsertOp insertOp = nullptr;
    mlir::subop::LookupOp lookupOp = nullptr;
    mlir::subop::NestedMapOp nestedMapOp = nullptr;
    mlir::Operation* sourceOp = nullptr;
    bool tryConstruct(mlir::subop::InsertOp op){
        if(!op) return false;
        insertOp = op;
        for(const auto& operand: op.getOperands()){
            auto defineOp = operand.getDefiningOp();
            if(mlir::isa<mlir::subop::GenericCreateOp>(defineOp)) createOp = mlir::cast<mlir::subop::GenericCreateOp>(defineOp);
            else sourceOp = defineOp;
        }
        if(!createOp) return false;
        for(const auto& user: createOp.getResult().getUsers()){
            if(mlir::isa<mlir::subop::LookupOp>(user)) lookupOp = mlir::cast<mlir::subop::LookupOp>(user);
        }
        if(!lookupOp) return false;
        for(const auto& user: lookupOp.getResult().getUsers()){
            if(mlir::isa<mlir::subop::NestedMapOp>(user)) nestedMapOp = mlir::cast<mlir::subop::NestedMapOp>(user);
        }
        if(!sourceOp || !nestedMapOp) return false;
        return true; 
    }
    Context(mlir::subop::InsertOp op){
        assert(0);
        insertOp = op;
        for(const auto& operand: op.getOperands()){
            auto defineOp = operand.getDefiningOp();
            if(mlir::isa<mlir::subop::GenericCreateOp>(defineOp)) createOp = mlir::cast<mlir::subop::GenericCreateOp>(defineOp);
            else sourceOp = defineOp;
        }
        for(const auto& user: createOp->getResult(0).getUsers()){
            if(mlir::isa<mlir::subop::LookupOp>(user)) lookupOp = mlir::cast<mlir::subop::LookupOp>(user);
        }
    }
    Context() = default;
};
class DominantContext{
public:
    Context* dominant;
    vector<Context*> dominated;
    DominantContext(Context* _dominant, vector<Context*> _dominated):
        dominant(_dominant), dominated(_dominated){}
};

class HashContext{
private:
    void findAncestor(mlir::Operation* now, vector<mlir::Operation*>& ancestors){
        now->dump();
        if(now->getNumOperands() == 0){
            ancestors.emplace_back(now);
            return;
        }
        for(const auto& operand: now->getOperands()){
            findAncestor(operand.getDefiningOp(), ancestors);
        }
    }
    
public:
    vector<DominantContext*> dctx;
    HashContext(mlir::Operation* root){
        vector<Context*> ctx;
        root->walk([&](mlir::subop::InsertOp op){
            auto tmp = new Context();
            if(tmp->tryConstruct(op)) ctx.emplace_back(tmp);
        });
        for(const auto& c: ctx) c->insertOp.dump();
        cout << endl;
        unordered_map<mlir::Operation*, vector<Context*>> ancestor2Ctx;
        for(const auto& c: ctx){
            vector<mlir::Operation*> ancs;
            findAncestor(c->sourceOp, ancs);
            cout << "over" << endl;
            if(ancs.size() > 1) continue;
            auto anc = ancs[0];
            ancestor2Ctx[anc].emplace_back(c);
        }
        for(const auto& [anc, cs]: ancestor2Ctx){
            anc->dump();
            for(const auto& c: cs) c->insertOp.dump();
            cout << endl;
        }
        for(const auto& [anc, cs]: ancestor2Ctx){
            if(cs.size() > 1){
                vector<Context*> dominated;
                for(int i = 1; i < cs.size(); i++) dominated.emplace_back(cs[i]);
                dctx.emplace_back(new DominantContext(cs[0], dominated));
            }
        }
    }


};
class ReuseHashMultiMapPass : public mlir::PassWrapper<ReuseHashMultiMapPass, mlir::OperationPass<mlir::ModuleOp>> {
    public:
    MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(ReuseHashMultiMapPass)
    virtual llvm::StringRef getArgument() const override { return "subop-reuse-hash-multimap"; }
    void killOp(mlir::Operation* op){
        op->dropAllDefinedValueUses();
        op->dropAllReferences();
        op->dropAllUses();
        op->erase();
    }

    void runOnOperation() override {
        auto columnUsageAnalysis = getAnalysis<mlir::subop::ColumnUsageAnalysis>();
        
        cout << "ReuseHashMultiMapPass" << endl;
        

        HashContext hc(getOperation());
        for(const auto& singledctx: hc.dctx){
            auto dominant = singledctx->dominant;
            auto hmRefType = mlir::subop::MultiMapEntryRefType::get(&getContext(), dominant->createOp.getType().cast<mlir::subop::MultiMapType>());
            
            mlir::subop::SubOpStateUsageTransformer transformer(columnUsageAnalysis, &getContext(), [&](mlir::Operation* op, mlir::Type type) -> mlir::Type {
                return llvm::TypeSwitch<mlir::Operation*, mlir::Type>(op)
                    .Case([&](mlir::subop::ScanListOp scanListOp) {
                        return hmRefType;
                    })
                    .Case([&](mlir::subop::GatherOp gatherOp) {
                        return hmRefType;
                    })
                    .Case([&](mlir::subop::LookupOp lookupOp){
                        return hmRefType;
                    })
                    .Default([&](mlir::Operation* op) {
                        assert(false && "not supported yet");
                        return mlir::Type();
                    });
            });
            for(const auto& dominated: singledctx->dominated){
                std::unordered_map<std::string, std::string> memberMapping;
                dominated->createOp.getRes().replaceAllUsesWith(dominant->createOp.getRes());
                for(const auto& [oldAttr, newAttr]: llvm::zip(dominated->createOp.getCreatedMembers(), dominant->createOp.getCreatedMembers())){
                    memberMapping[oldAttr] = newAttr;
                }
                
                transformer.mapMembers(memberMapping);
                transformer.updateValue(dominated->insertOp.getState(), dominant->createOp.getType().cast<mlir::subop::MultiMapType>());
                for(const auto& opInBlock: dominated->nestedMapOp.getRegion().getOps()){
                    if(mlir::isa<mlir::subop::ScanListOp>(opInBlock)){
                        auto scanListOp = mlir::cast<mlir::subop::ScanListOp>(opInBlock);
                        transformer.updateValue(scanListOp.getList(), mlir::subop::ListType::get(&getContext(), hmRefType));
                    }else if(mlir::isa<mlir::subop::GatherOp>(opInBlock)){
                        auto gatherOp = mlir::cast<mlir::subop::GatherOp>(opInBlock);
                        transformer.replaceColumn(gatherOp.getRef().getColumnPtr().get(), gatherOp.getRef().getColumnPtr().get());
                    }
                }
                killOp(dominated->createOp);
                killOp(dominated->insertOp);
            }
            

            
        }
        
        getOperation().dump();
        cout << "ReuseHashMultiMapPass" << endl;
        
    }
};
} // end anonymous namespace

std::unique_ptr<mlir::Pass> mlir::subop::createReuseHashMultiMapPass() { return std::make_unique<ReuseHashMultiMapPass>(); }
