#include "oatpp-sqlite/orm.hpp"
#include "oatpp/core/base/Environment.hpp"

#include <memory>

static int test() {
  auto provider = std::make_shared<oatpp::sqlite::ConnectionProvider>(":memory:");
  auto executor = std::make_shared<oatpp::sqlite::Executor>(provider);
  oatpp::orm::DbClient db(executor);

  auto result = db.executeQuery("SELECT 6 * :factor", {{"factor", oatpp::Int32(7)}});
  if (!result->isSuccess()) return 1;

  auto rows = result->fetch<oatpp::Vector<oatpp::Vector<oatpp::Int32>>>();
  if (!rows || rows->size() != 1 || !rows[0] || rows[0]->size() != 1 ||
      rows[0][0].getValue(0) != 42) return 2;

  // No transaction is active, so SQLite must reject the rollback.
  auto rollback = executor->rollback(result->getConnection());
  auto message = rollback->getErrorMessage();
  if (rollback->isSuccess() || !message || message->empty()) return 3;
  return 0;
}

int main() {
  oatpp::base::Environment::init();
  int status = test();
  oatpp::base::Environment::destroy();
  return status;
}
