#include "./ReqHandler.h"

namespace pixeler
{
  bool ReqHandler::process(HttpServer& server, HTTPMethod requestMethod, String requestUri)
  {
    return handle(server, requestMethod, requestUri);
  }
}  // namespace pixeler
