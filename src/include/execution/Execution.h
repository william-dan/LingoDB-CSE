#ifndef EXECUTION_EXECUTION_H
#define EXECUTION_EXECUTION_H
#include "Backend.h"
#include "Error.h"
#include "Frontend.h"
#include "ResultProcessing.h"
#include "mlir/Dialect/RelAlg/IR/RelAlgOps.h"
#include "mlir/Dialect/RelAlg/Passes.h"
#include <mlir/Dialect/RelAlg/Transforms/queryopt/QueryGraph.h>
#include "Timing.h"
namespace mlir {
class ModuleOp;
} // namespace mlir
namespace execution {
class QueryOptimizer {
   protected:
   runtime::Session* session;
   runtime::Catalog* catalog;
   std::unordered_map<std::string, double> timing;
   Error error;
   bool verify = true;

   public:
   runtime::Catalog* getDatabase() const {
      return catalog;
   }
   void setCatalog(runtime::Catalog* catalog) {
      QueryOptimizer::catalog = catalog;
   }
   runtime::Session* getSession() const {
      return session;
   }
   void setSession(runtime::Session* session) {
      QueryOptimizer::session = session;
   }
   void disableVerification() {
      verify = false;
   }
   const std::unordered_map<std::string, double>& getTiming() const {
      return timing;
   }
   Error& getError() { return error; }
   virtual void optimize(mlir::ModuleOp& moduleOp) = 0;
   virtual ~QueryOptimizer() {}
};
class LoweringStep {
   protected:
   runtime::Catalog* catalog;
   std::unordered_map<std::string, double> timing;
   Error error;
   bool verify = true;

   public:
   runtime::Catalog* getCatalog() const {
      return catalog;
   }
   const std::unordered_map<std::string, double>& getTiming() const {
      return timing;
   }
   void setCatalog(runtime::Catalog* catalog) {
      LoweringStep::catalog = catalog;
   }
   void disableVerification() {
      verify = false;
   }
   Error& getError() { return error; }
   virtual void implement(mlir::ModuleOp& moduleOp) = 0;
   virtual ~LoweringStep() {}
};

struct QueryExecutionConfig {
   std::unique_ptr<Frontend> frontend;
   std::unique_ptr<QueryOptimizer> queryOptimizer;
   std::vector<std::unique_ptr<LoweringStep>> loweringSteps;
   std::unique_ptr<ExecutionBackend> executionBackend;
   std::unique_ptr<ResultProcessor> resultProcessor;
   std::unique_ptr<TimingProcessor> timingProcessor;
   bool trackTupleCount = false;
   bool parallel=true;
};

enum class ExecutionMode {
   SPEED = 0, //Aim for maximum speed (no verification of generated MLIR
   DEFAULT = 1, //Execute without introducing extra steps for debugging/profiling, but verify generated MLIR
   PERF = 2, //Profiling
   DEBUGGING = 3, //Make generated code debuggable
   CHEAP = 4, // compile as cheap (compile time) as possible
   EXTREME_CHEAP = 5, // compile as cheap (compile time) as possible, don't verify MLIR module
   C = 6,
};
std::unique_ptr<QueryExecutionConfig> createQueryExecutionConfig(ExecutionMode runMode, bool sqlInput);
std::unique_ptr<QueryExecutionConfig> createSubQueryExecutionConfig(ExecutionMode runMode, bool sqlInput);

ExecutionMode getExecutionMode();
class SQLToQueryGraphExecuter;

class QueryExecuter {
   protected:
   std::unique_ptr<QueryExecutionConfig> queryExecutionConfig;
   std::unique_ptr<runtime::ExecutionContext> executionContext;
   std::optional<std::string> data;
   std::optional<std::string> file;
   // std::optional<Node*> ASTNode;
   public:
   QueryExecuter(std::unique_ptr<QueryExecutionConfig> queryExecutionConfig, std::unique_ptr<runtime::ExecutionContext> executionContext) : queryExecutionConfig(std::move(queryExecutionConfig)), executionContext(std::move(executionContext)), data(), file() {}
   void fromData(std::string data) {
      this->data = data;
   }
   void fromFile(std::string file) {
      this->file = file;
   }
   // void fromASTNode(Node* ASTNode) {
   //    this->ASTNode = ASTNode;
   // }
   virtual void execute() = 0;
   QueryExecutionConfig& getConfig() { return *queryExecutionConfig; }

   static std::unique_ptr<QueryExecuter> createDefaultExecuter(std::unique_ptr<QueryExecutionConfig> queryExecutionConfig, runtime::Session& session);
   static std::unique_ptr<execution::SQLToQueryGraphExecuter> createSQLToQueryGraphExecuter(std::unique_ptr<QueryExecutionConfig> queryExecutionConfig, runtime::Session& session, std::string& rawSql);
   
   virtual ~QueryExecuter() {}
};

class SQLToQueryGraphExecuter: public QueryExecuter {
public:
   std::string rawSql;
   std::shared_ptr<mlir::relalg::QueryGraph> qGraphPtr;
   void handleError(std::string phase, Error& e) {
      if (e) {
         std::cerr << phase << ": " << e.getMessage() << std::endl;
         exit(1);
      }
   }
   void handleTiming(const std::unordered_map<std::string, double>& timing) {
      if (queryExecutionConfig->timingProcessor) {
         queryExecutionConfig->timingProcessor->addTiming(timing);
      }
   }
   
public:
   using QueryExecuter::QueryExecuter;
   SQLToQueryGraphExecuter(std::unique_ptr<QueryExecutionConfig> queryExecutionConfig, std::unique_ptr<runtime::ExecutionContext> executionContext, std::string& rawSql):
      QueryExecuter(std::move(queryExecutionConfig), std::move(executionContext)), rawSql(rawSql), qGraphPtr(std::make_shared<mlir::relalg::QueryGraph>(0)){}
   void execute() override;

};
} // namespace execution
#endif //EXECUTION_EXECUTION_H