#include "oatpp-swagger/Generator.hpp"
#include "oatpp/core/base/Environment.hpp"

#include <memory>

static int checkDocument() {
  using oatpp::swagger::DocumentInfo;
  using oatpp::swagger::Generator;

  Generator::Endpoints endpoints;
  endpoints.append(Generator::Endpoint::createShared(nullptr, [] {
    auto info = Generator::Endpoint::Info::createShared();
    info->name = "getBook";
    info->method = "GET";
    info->path = "books/{id}";
    info->pathParams.add<oatpp::Int64>("id");
    return info;
  }));

  DocumentInfo::Builder builder;
  auto info = builder.setTitle("Catalog").setVersion("2.1").build();
  Generator generator(std::make_shared<Generator::Config>());
  auto doc = generator.generateDocument(info, endpoints);
  if (!doc || doc->openapi != "3.0.0" || !doc->info ||
      doc->info->title != "Catalog" || doc->info->version != "2.1")
    return 1;
  if (!doc->paths || doc->paths->size() != 1)
    return 2;
  auto path = doc->paths.getValueByKey("/books/{id}");
  if (!path || !path->operationGet || path->operationGet->operationId != "getBook")
    return 3;
  auto params = path->operationGet->parameters;
  if (!params || params->size() != 1)
    return 4;
  auto id = params->front();
  if (!id || id->name != "id" || id->in != "path" || !id->schema ||
      id->schema->type != "integer" || id->schema->format != "int64")
    return 5;
  return 0;
}

int main() {
  oatpp::base::Environment::init();
  int result = checkDocument();
  oatpp::base::Environment::destroy();
  return result;
}
