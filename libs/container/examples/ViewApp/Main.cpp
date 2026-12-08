#include <iostream>
#include <optional>
#include <string_view>
#include <vector>
#include <cstring>
#include <span>

#include "container/Bound.hpp"

namespace Http {
using Header = std::pair<std::string_view, std::string_view>;
using HeaderList = std::vector<Header>;

struct RequestView {
  std::string_view method;
  std::string_view uri;
  std::string_view version;
  std::span<const Header> headers;
  std::string_view body;
};

using BoundRequest = sb::Bound<RequestView, HeaderList>;

}  // namespace Http

auto parse_http_request(std::vector<std::byte>&& buffer) -> std::optional<Http::BoundRequest> {
  std::string_view data(reinterpret_cast<const char*>(buffer.data()), buffer.size());

  auto line_end = data.find("\r\n");
  if (line_end == std::string_view::npos) return std::nullopt;

  auto request_line = data.substr(0, line_end);

  auto sp1 = request_line.find(' ');
  if (sp1 == std::string_view::npos) return std::nullopt;

  auto sp2 = request_line.find(' ', sp1 + 1);
  if (sp2 == std::string_view::npos) return std::nullopt;

  auto method = request_line.substr(0, sp1);
  auto uri = request_line.substr(sp1 + 1, sp2 - sp1 - 1);
  auto version = request_line.substr(sp2 + 1);

  Http::HeaderList headers;
  std::size_t pos = line_end + 2;

  while (pos < data.size()) {
    auto next_end = data.find("\r\n", pos);
    if (next_end == std::string_view::npos) return std::nullopt;

    if (next_end == pos) {
      pos += 2;
      break;
    }

    auto header_line = data.substr(pos, next_end - pos);
    auto colon = header_line.find(':');
    if (colon == std::string_view::npos) return std::nullopt;

    auto name = header_line.substr(0, colon);
    auto value = header_line.substr(colon + 1);
    if (!value.empty() && value.front() == ' ') value.remove_prefix(1);

    headers.emplace_back(name, value);
    pos = next_end + 2;
  }

  auto body = data.substr(pos);

  Http::RequestView view{method, uri, version, headers, body};
  return Http::BoundRequest(std::move(buffer), std::move(view), std::move(headers));
}

// ---------------------------------------------------------------------------
// Demo
// ---------------------------------------------------------------------------

auto print_req(Http::BoundRequest& req) -> void {
  std::cout << "Method:  " << req->method << "\n"
            << "URI:     " << req->uri << "\n"
            << "Version: " << req->version << "\n";

  for (const auto& [name, value] : req->headers) {
    std::cout << "Header:  " << name << ": " << value << "\n";
  }

  std::cout << "Body:    [" << req->body << "]\n";
  std::cout << "\n";
}

static const char raw[] =
    "GET /index.html HTTP/1.1\r\n"
    "Host: example.com\r\n"
    "Accept: text/html\r\n"
    "\r\n";

int main() {
  std::vector<std::byte> buf(sizeof(raw) - 1);
  std::memcpy(buf.data(), raw, buf.size());

  std::cout << "Sizes\n";
  std::cout << "- RawBuffer: " << sizeof(raw) << " bytes\n";
  std::cout << "- Http::RequestView: " << sizeof(Http::RequestView) << " bytes\n";
  std::cout << "- Http::BoundRequest: " << sizeof(Http::BoundRequest) << " bytes\n";
  std::cout << "\n";

  auto result = parse_http_request(std::move(buf));
  if (!result.has_value()) {
    std::cerr << "parse failed\n";
    return 1;
  }

  buf.clear();

  auto& req = result.value();
  print_req(req);

  auto moved = std::move(*result);
  print_req(moved);

  return 0;
}
