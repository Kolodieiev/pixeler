#include "./ReqHandler.h"

#include <MD5Builder.h>
#include <WString.h>
#include <base64.h>

namespace pixeler
{
  bool ReqHandler::process(HttpServer& server, HTTPMethod requestMethod, String requestUri)
  {
    return handle(server, requestMethod, requestUri);
  }
}  // namespace pixeler
