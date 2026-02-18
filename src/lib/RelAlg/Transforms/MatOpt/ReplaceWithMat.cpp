#include "mlir/Dialect/RelAlg/IR/RelAlgOps.h"
#include "mlir/Dialect/RelAlg/Passes.h"
#include "runtime/Catalog.h"
#include "execution/Execution.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/DPhyp.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/GOO.h"
#include "mlir/Dialect/RelAlg/Transforms/queryopt/QueryGraphBuilder.h"
#include "mlir/Dialect/RelAlg/Transforms/MatOpt/GraphMatcher.h"
#include "mlir/Dialect/SubOperator/SubOperatorDialect.h"
#include "mlir/Dialect/SubOperator/SubOperatorOps.h"
#include "mlir/Transforms/DialectConversion.h"
#include "mlir/Transforms/GreedyPatternRewriteDriver.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/TypeSwitch.h"
#include <vector>
#include <assert.h>
#include <iostream>

namespace {
using std::cout, std::endl;
class RewriteJoin: public mlir::RewritePattern {
    std::vector<mlir::Operation*>& joins;
    runtime::Catalog& catalog;
    std::vector<std::string>& materializedViewNames;
    std::unordered_map<std::string, const mlir::tuples::Column*>& translateContext;
    mlir::Type createBaseTypeFromColumnType(mlir::MLIRContext* context, const runtime::ColumnType& colType) const {
        auto asInt = [](std::variant<size_t, std::string> intOrStr) -> size_t {
            if (std::holds_alternative<size_t>(intOrStr)) {
                return std::get<size_t>(intOrStr);
            } else {
                return std::stoll(std::get<std::string>(intOrStr));
            }
        };
        if (colType.base == "bool") return mlir::IntegerType::get(context, 1);
        if (colType.base == "int") return mlir::IntegerType::get(context, asInt(colType.modifiers.at(0)));
        if (colType.base == "index") return mlir::IndexType::get(context);
        if (colType.base == "float") return asInt(colType.modifiers.at(0)) == 32 ? mlir::FloatType::getF32(context) : mlir::FloatType::getF64(context);
        if (colType.base == "date") return mlir::db::DateType::get(context, mlir::db::symbolizeDateUnitAttr(std::get<std::string>(colType.modifiers.at(0))).value());
        if (colType.base == "string") return mlir::db::StringType::get(context);
        if (colType.base == "char") return mlir::db::CharType::get(context, asInt(colType.modifiers.at(0)));
        if (colType.base == "decimal") return mlir::db::DecimalType::get(context, asInt(colType.modifiers.at(0)), asInt(colType.modifiers.at(1)));
        if (colType.base == "interval") return mlir::db::IntervalType::get(context, std::get<std::string>(colType.modifiers.at(0)) == "daytime" ? mlir::db::IntervalUnitAttr::daytime : mlir::db::IntervalUnitAttr::months);
        if (colType.base == "timestamp") return mlir::db::TimestampType::get(context, mlir::db::TimeUnitAttr::second);
        assert(false);
        return mlir::Type();
    }
    mlir::Type createTypeFromColumnType(mlir::MLIRContext* context, const runtime::ColumnType& colType) const {
        mlir::Type baseType = createBaseTypeFromColumnType(context, colType);
        return colType.nullable ? mlir::db::NullableType::get(context, baseType) : baseType;
    }
public:

    /// This overload constructs a pattern that only matches operations with the
    /// root name of `MyOp`.
    RewriteJoin(
        mlir::MLIRContext *_context, 
        std::vector<mlir::Operation*>& _joins, 
        runtime::Catalog& _catalog, 
        std::vector<std::string>& _materializedViewNames,
        std::unordered_map<std::string, const mlir::tuples::Column*>& _translateContext
    ):
        mlir::RewritePattern(MatchAnyOpTypeTag(), mlir::PatternBenefit(1), _context),
        joins(_joins),
        catalog(_catalog),
        materializedViewNames(_materializedViewNames),
        translateContext(_translateContext)
        {
            cout << "RewriteJoin constructed" << endl;
        }
    mlir::LogicalResult
    matchAndRewrite(mlir::Operation *op, mlir::PatternRewriter &rewriter) const override {
        cout << "RewriteJoin matchAndRewrite" << endl;
        
        int idx = -1;
        for(int i = 0; i < joins.size(); i++){
            cout << i << endl;
            op->dump();
            joins[i]->dump();
            if(joins[i] == op){
                idx = i;
                break;
            }
        }
        if(idx == -1) return mlir::failure();
        auto materializedViewName = materializedViewNames[idx];

        auto& attrManager = getContext()->getLoadedDialect<mlir::tuples::TupleStreamDialect>()->getColumnManager();
        

        std::vector<mlir::NamedAttribute> columns;
        auto materializedViewsRelation = catalog.findRelation(materializedViewName);
        assert(materializedViewsRelation);
        auto matMetaData = materializedViewsRelation->getMetaData();
        auto alias = materializedViewName;
        char lastCharacter = alias.back();
        cout << "getMetaData done" << endl;
        // cout << "3" << endl;
        std::string scopeName = attrManager.getUniqueScope(alias + (isdigit(lastCharacter) ? "_" : ""));
        cout << "attrManager.getUniqueScope done" << endl;
        // TranslationContext context;
        for (auto c : matMetaData->getOrderedColumns()) {
            std::cout << c << std::endl;
            auto attrDef = attrManager.createDef(scopeName, c);
            // cout << "a" << endl;
            attrDef.getColumn().type = createTypeFromColumnType(getContext(), matMetaData->getColumnMetaData(c)->getColumnType());
            // cout << "b" << endl;
            columns.push_back(rewriter.getNamedAttr(c, attrDef));
            // cout << "c" << endl;
            translateContext[alias + "." + c] = &attrDef.getColumn();
        }
        cout << "before create baseTable" << endl;
        rewriter.replaceOpWithNewOp<mlir::relalg::BaseTableOp>(
            op,
            mlir::tuples::TupleStreamType::get(getContext()), 
            materializedViewName, 
            mlir::relalg::TableMetaDataAttr::get(getContext(), 
            std::make_shared<runtime::TableMetaData>()), 
            rewriter.getDictionaryAttr(columns)
        );
        
        cout << "create baseTable done" << endl;
        std::swap(joins[idx], joins.back());
        joins.pop_back();

        return mlir::success();
    }

   
        
    
};

class FixMaterializeOp: public mlir::OpRewritePattern<mlir::relalg::MaterializeOp> {
    std::vector<std::string>& materializedViewNames;
    std::vector<std::string>& joinLHSTableAliases;
    std::vector<std::string>& joinRHSTableAliases;
    std::unordered_map<std::string, const mlir::tuples::Column*>& translateContext;

    
    public:
    /// We register this pattern to match every toy.transpose in the IR.
    /// The "benefit" is used by the framework to order the patterns and process
    /// them in order of profitability.
    FixMaterializeOp(
        mlir::MLIRContext *context, 
        std::unordered_map<std::string, const mlir::tuples::Column*>& _translateContext,
        std::vector<std::string>& _materializedViewNames,
        std::vector<std::string>& _joinLHSTableAliases,
        std::vector<std::string>& _joinRHSTableAliases
    ): 
    OpRewritePattern<mlir::relalg::MaterializeOp>(context, /*benefit=*/1),
    translateContext(_translateContext),
    materializedViewNames(_materializedViewNames),
    joinLHSTableAliases(_joinLHSTableAliases),
    joinRHSTableAliases(_joinRHSTableAliases)
    {
        std::cout << "FixMaterializeOp constructed" << std::endl;
    }

    int isJoinTableAlias(std::string& name) const {
        for(int i = 0; i < joinLHSTableAliases.size(); i++){
            if(name == joinLHSTableAliases[i]) return i;
        }
        for(int i = 0; i < joinRHSTableAliases.size(); i++){
            if(name == joinRHSTableAliases[i]) return i;
        }
        return -1;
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
        op.dump();
        auto& attrManager = getContext()->getLoadedDialect<mlir::tuples::TupleStreamDialect>()->getColumnManager();
        auto& memberManager = getContext()->getLoadedDialect<mlir::subop::SubOperatorDialect>()->getMemberManager();
        
        auto cols = op.getCols();
        auto columns = op.getColumns();
        assert(cols.size() == columns.size() && "cols size != columns size");
        bool isChanged = false;
        for(int i = 0; i < cols.size(); i++){
            cout << i << endl;
            auto col = cols[i];
            auto column = mlir::dyn_cast_or_null<mlir::StringAttr>(columns[i]);
            assert(column);
            auto colRef = mlir::dyn_cast_or_null<mlir::tuples::ColumnRefAttr>(col);
            assert(colRef);
            auto tableName = colRef.getName().getRootReference().str();
            int idx = this->isJoinTableAlias(tableName);
            if(idx != -1) {
                isChanged = true;
                auto colFromContextIter = translateContext.find(
                    materializedViewNames[idx] + "." + colRef.getName().getLeafReference().str()
                );

                assert(colFromContextIter != translateContext.end());
                auto colFromContext = (*colFromContextIter).second;
                auto attrRef = attrManager.createRef(colFromContext);
                attrs.emplace_back(attrRef);
                colTypes.emplace_back(mlir::TypeAttr::get(colFromContext->type));
            }else{
                attrs.emplace_back(colRef);
                colTypes.emplace_back(mlir::TypeAttr::get(colRef.getColumn().type));
            }
            names.emplace_back(columns[i]);
            colMemberNames.emplace_back(rewriter.getStringAttr(memberManager.getUniqueMember(column.str())));
            
        }
        if(!isChanged) return mlir::failure();
        for(const auto& attr: attrs) {
            attr.dump();
        }

        auto resultTableType = mlir::subop::ResultTableType::get(getContext(), mlir::subop::StateMembersAttr::get(getContext(), rewriter.getArrayAttr(colMemberNames), rewriter.getArrayAttr(colTypes)));

        std::cout << "before replaceOpWithNewOp" << std::endl;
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

class FixJoinOp: public mlir::OpRewritePattern<mlir::relalg::SelectionOp> {
    std::vector<std::string>& materializedViewNames;
    std::vector<std::string>& joinLHSTableAliases;
    std::vector<std::string>& joinRHSTableAliases;
    int isJoinTableAlias(std::string& name) const {
        for(int i = 0; i < joinLHSTableAliases.size(); i++){
            if(name == joinLHSTableAliases[i]) return i;
        }
        for(int i = 0; i < joinRHSTableAliases.size(); i++){
            if(name == joinRHSTableAliases[i]) return i;
        }
        return -1;
    }
public:
    FixJoinOp(
        mlir::MLIRContext* _context,
        std::vector<std::string>& _materializedViewNames,
        std::vector<std::string>& _joinLHSTableAliases,
        std::vector<std::string>& _joinRHSTableAliases
    ):
        OpRewritePattern<mlir::relalg::SelectionOp>(_context, /*benefit=*/1),
        materializedViewNames(materializedViewNames),
        joinLHSTableAliases(_joinLHSTableAliases),
        joinRHSTableAliases(_joinRHSTableAliases)
        {}
    mlir::LogicalResult matchAndRewrite(mlir::relalg::SelectionOp op, mlir::PatternRewriter &rewriter) const override {  
        auto selection = mlir::cast<PredicateOperator>(op.getOperation());
        auto returnOp = mlir::cast<mlir::tuples::ReturnOp>(selection.getPredicateBlock().getTerminator());
        if (returnOp.getResults().empty()) return mlir::failure();
        mlir::Value v = returnOp.getResults()[0];
        if (auto cmpOp = mlir::dyn_cast_or_null<mlir::db::CmpOp>(v.getDefiningOp())) {
            if (!cmpOp.isEqualityPred(true)) return mlir::failure();
            if (auto leftColref = mlir::dyn_cast_or_null<mlir::tuples::GetColumnOp>(cmpOp.getLeft().getDefiningOp())) {
                if (auto rightColref = mlir::dyn_cast_or_null<mlir::tuples::GetColumnOp>(cmpOp.getRight().getDefiningOp())) {
                    auto LHS = leftColref.getAttr().getName().getRootReference().str();
                    auto RHS = rightColref.getAttr().getName().getRootReference().str();
                    auto leftIdx = isJoinTableAlias(LHS);
                    auto rightIdx = isJoinTableAlias(RHS);
                    if(leftIdx != -1) {

                    }
                    // if(LHS == joinLHSTableAlias || LHS == joinRHSTableAlias) {
                    //     auto attr = context.getAttribute(materializedViewsName + "." + leftColref.getAttr().getName().getLeafReference().str());
                    //     assert(attr);
                    //     leftColref.setAttrAttr(attrManager.createRef(attr));
                    // }
                    // if(RHS == joinLHSTableAlias || RHS == joinRHSTableAlias) {
                    //     auto attr = context.getAttribute(materializedViewsName + "." + rightColref.getAttr().getName().getLeafReference().str());
                    //     assert(attr);
                    //     rightColref.setAttrAttr(attrManager.createRef(attr));
                    // }
                    return mlir::success();
                }
            }
        }
        return mlir::failure();
    }
};


class ReplaceWithMaterializedView : public mlir::PassWrapper<ReplaceWithMaterializedView, mlir::OperationPass<mlir::func::FuncOp>> {
    virtual llvm::StringRef getArgument() const override { return "relalg-replace-with-materialized-view"; }
    runtime::Catalog& catalog;
    runtime::Session& session;

    mlir::relalg::GraphMatcher* graphMatcher;
    std::vector<std::string> materializedViewNames;
    std::vector<std::string> joinLHSTableAliases, joinRHSTableAliases;
    std::vector<mlir::relalg::QueryGraph::JoinEdge*> hitJoinEdges;
    mlir::relalg::QueryGraphBuilder* queryGraphBuilder;
    

    public:
    ReplaceWithMaterializedView(runtime::Catalog& _catalog, runtime::Session& _session):
        catalog(_catalog), session(_session){}
    MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(ReplaceWithMaterializedView)
    private:
    llvm::SmallPtrSet<mlir::Operation*, 12> alreadyOptimized;
    // defines
    const std::string MATERIALIZED_PREFIX = "_system";
    // tools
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
    // 1. generate QueryGraph (builtin)
    // 2. get table information from Catalog
    // 3. traverse QueryGraph's edges
    // 4. QueryGraph to Plan
    // 5. Plan to RelAlg IR (builtin)

    Operator optimize(Operator op) {
        std::cout << "Enter Replace With Mat Pass" << std::endl;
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
            //1. generate querygraph
            queryGraphBuilder = new mlir::relalg::QueryGraphBuilder(op, alreadyOptimized);
            queryGraphBuilder->generate();
            mlir::relalg::QueryGraph& queryGraph = queryGraphBuilder->getQueryGraph();
            queryGraph.estimate();
            // queryGraph.dump();
            graphMatcher = new mlir::relalg::GraphMatcher(queryGraph);
            


            //3. traverse QueryGraph's edges
            auto& joinEdges = queryGraph.getJoinEdges();
            for(auto& joinEdge: joinEdges){
                // joinEdge.op->print();
                std::vector<std::string> rhs_table_names, lhs_table_names;
                
                auto bitmap = joinEdge.left.storage;
                auto currbit = bitmap.find_first();
                while(currbit != -1){
                    auto node = queryGraph.getNodes()[currbit];
                    for(auto attr: node.op->getAttrs()){
                        if(attr.getName().str() == "table_identifier"){
                            auto attr_table = llvm::dyn_cast<mlir::StringAttr>(attr.getValue());
                            
                            lhs_table_names.emplace_back(attr_table.str());
                            break;
                        }
                    } 
                    currbit = bitmap.find_next(currbit);
                }

                bitmap = joinEdge.right.storage;
                currbit = bitmap.find_first();
                while(currbit != -1){
                    auto node = queryGraph.getNodes()[currbit];
                    for(auto attr: node.op->getAttrs()){
                        if(attr.getName().str() == "table_identifier"){
                            auto attr_table = llvm::dyn_cast<mlir::StringAttr>(attr.getValue());
                            
                            rhs_table_names.emplace_back(attr_table.str());
                            break;
                        }
                    } 
                    currbit = bitmap.find_next(currbit);
                }
                if(lhs_table_names.size() > 1 || rhs_table_names.size() > 1) continue;
                // check if there's any MatView in Catalog
                std::vector<std::string> tot_table_names;
                for(const auto& str: lhs_table_names) tot_table_names.emplace_back(str);
                for(const auto& str: rhs_table_names) tot_table_names.emplace_back(str);
                std::sort(tot_table_names.begin(), tot_table_names.end());

                auto matViewName = MATERIALIZED_PREFIX;
                for(const auto& str: tot_table_names) matViewName += "_" + str;
                // std::cout << "Need Mat View " << matViewName << std::endl;
                auto relation = catalog.findRelation(matViewName);
                if(relation){
                    // std::cout << "found Relation" << std::endl;
                    auto metaData = relation.get()->getMetaData();
                    auto rawSql = metaData.get()->rawSql;
                    std::cout << rawSql << std::endl;
                    // get meta data of the relation
                    auto exeConfig = execution::createSubQueryExecutionConfig(execution::ExecutionMode::DEFAULT, true);
                    // std::cout << "createQueryExecutionConfig done" << std::endl;
                    auto qGraphExecuter = execution::QueryExecuter::createSQLToQueryGraphExecuter(
                        std::move(exeConfig), session, rawSql
                    );
                    // std::cout << "createSQLToQueryGraphExecuter done" << std::endl;
                    
                    qGraphExecuter.get()->execute(); 
                    // std::cout << "execute done" << std::endl;
                    
                    auto subGraph = qGraphExecuter.get()->qGraphPtr.get();
                    // subGraph->dump();
                    if(graphMatcher->singleEdgeMatch(joinEdge, *subGraph)){
                        materializedViewNames.emplace_back(matViewName);
                        auto LRs = graphMatcher->getJoinAlias(joinEdge);
                        assert(LRs.first.length() && LRs.second.length() && "join alias name is null");
                        joinLHSTableAliases.emplace_back(LRs.first);
                        joinRHSTableAliases.emplace_back(LRs.second);
                        hitJoinEdges.emplace_back(&joinEdge);
                    }
                    
                }

                


            }
            return op;
        }
           
    }
    // 1. detect all possible rewrite
    // 2. adjust join tree to prepare for the rewrite
    // 3. the actual rewrite happens
    // 4. fix MLIR to make it consistant with the rewrite
    void runOnOperation() override {
        // std::cout << "start dumping MODULE" << std::endl;
        // getOperation().dump();
    
        //walk over all operators:
        getOperation()->walk([&](Operator op) {
            //check if current operator is root for join order optimization
            if (isOptimizationRoot(op.getOperation())) {
                //if so: optimize subtree
                optimize(op);
            }
        });
        assert(graphMatcher);
        std::cout << "hitJoinEdges.size is " << hitJoinEdges.size() << std::endl;
        std::cout << "before patterns" << std::endl;
        std::vector<mlir::Operation*> joinOps;
        for(const auto& joinEdge: hitJoinEdges){
            joinOps.emplace_back(joinEdge->op.getOperation());
            
        }
        std::unordered_map<std::string, const mlir::tuples::Column*> translateContext;
        mlir::RewritePatternSet patternsPhase1(&getContext());
        patternsPhase1.insert<RewriteJoin>(&getContext(), joinOps, catalog, materializedViewNames, translateContext);
        if (mlir::applyPatternsAndFoldGreedily(getOperation().getRegion(), std::move(patternsPhase1)).failed()) {
            signalPassFailure();
        }
        mlir::RewritePatternSet patternsPhase2(&getContext());

        patternsPhase2.insert<FixMaterializeOp>(&getContext(), translateContext, materializedViewNames, joinLHSTableAliases, joinRHSTableAliases);
        // patternsPhase2.insert<FixJoinOp>(&getContext(), translateContext, materializedViewNames, joinLHSTableAliases, joinRHSTableAliases);
        
        if (mlir::applyPatternsAndFoldGreedily(getOperation().getRegion(), std::move(patternsPhase2)).failed()) {
            signalPassFailure();
        }
    }
};


} // end anonymous namespace


namespace mlir {
namespace relalg {
std::unique_ptr<Pass> createReplaceWithMaterializedViewPass(runtime::Catalog& catalog, runtime::Session& session) { 
    return std::make_unique<ReplaceWithMaterializedView>(catalog, session); 
}
} // end namespace relalg
} // end namespace mlir