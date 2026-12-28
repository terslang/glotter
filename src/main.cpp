#include "config.hpp"
#include "cpp-httplib/httplib.h"
#include "translation-bridge.hpp"
#include <format>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include <stdexcept>
#include <string>

#define JSON_CONTENT_TYPE "application/json"
#define PLAIN_TEXT_CONTENT_TYPE "text/plain"
#define HTML_CONTENT_TYPE "text/html"

int main() {
  glotter::TranslationBridge bridge;
  httplib::Server svr;

  // CORS support
  svr.Options("/(.*)",
              [&](const httplib::Request &req, httplib::Response &res) {
                res.status = httplib::StatusCode::NoContent_204;
              });

  svr.set_post_routing_handler(
      [&](const httplib::Request &req, httplib::Response &res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "*");
      });

  svr.Get("/version", [&](const httplib::Request &req, httplib::Response &res) {
    res.set_content(GLOTTER_VERSION, PLAIN_TEXT_CONTENT_TYPE);
  });

  svr.Get("/source-code",
          [&](const httplib::Request &req, httplib::Response &res) {
            res.status = httplib::StatusCode::MovedPermanently_301;
            res.set_header("Location", "https://github.com/terslang/glotter");
          });

  svr.Get("/languages",
          [&](const httplib::Request &req, httplib::Response &res) {
            StringBuffer s;
            Writer<StringBuffer> writer(s);
            writer.StartArray();
            for (const auto &lang : bridge.getSupportedLanguages()) {
              writer.StartObject();
              writer.Key("code");
              writer.String(lang.first.data());
              writer.Key("name");
              writer.String(lang.second.data());
              writer.EndObject();
            }
            writer.EndArray();

            res.set_content(s.GetString(), JSON_CONTENT_TYPE);
          });

  svr.Post("/translate", [&](const httplib::Request &req,
                             httplib::Response &res) {
    Document d;
    d.Parse(req.body.c_str());
    std::string from = d.HasMember("from")
                           ? (d["from"].IsString() ? d["from"].GetString() : "")
                           : "";
    std::string to = d.HasMember("to")
                         ? (d["to"].IsString() ? d["to"].GetString() : "")
                         : "";
    std::string text = d.HasMember("text")
                           ? (d["text"].IsString() ? d["text"].GetString() : "")
                           : "";

    if (from.empty() || to.empty() || text.empty()) {
      res.status = httplib::StatusCode::BadRequest_400;
      res.set_content("'text', 'from' or 'to' parameter cannot be empty",
                      PLAIN_TEXT_CONTENT_TYPE);
      return;
    }

    if (!bridge.isCodeValid(from)) {
      res.status = httplib::StatusCode::BadRequest_400;
      res.set_content(std::format("'{}' is not a valid language code", from),
                      PLAIN_TEXT_CONTENT_TYPE);
      return;
    }

    if (!bridge.isCodeValid(to)) {
      res.status = httplib::StatusCode::BadRequest_400;
      res.set_content(std::format("'{}' is not a valid language code", to),
                      PLAIN_TEXT_CONTENT_TYPE);
      return;
    }

    StringBuffer s;
    Writer<StringBuffer> writer(s);
    try {
      writer.StartObject();
      writer.Key("translation");
      writer.String(bridge.translate(text, from, to).c_str());
      writer.EndObject();
    } catch (const std::runtime_error) {
      res.status = httplib::StatusCode::InternalServerError_500;
      res.set_content("Translation failed", PLAIN_TEXT_CONTENT_TYPE);
      return;
    }

    res.set_content(s.GetString(), JSON_CONTENT_TYPE);
  });

  svr.Post("/transliterate", [&](const httplib::Request &req,
                                 httplib::Response &res) {
    Document d;
    d.Parse(req.body.c_str());
    std::string lang = d.HasMember("lang")
                           ? (d["lang"].IsString() ? d["lang"].GetString() : "")
                           : "";
    std::string text = d.HasMember("text")
                           ? (d["text"].IsString() ? d["text"].GetString() : "")
                           : "";

    if (lang.empty() || text.empty()) {
      res.status = httplib::StatusCode::BadRequest_400;
      res.set_content("'text' or 'lang' parameter cannot be empty",
                      PLAIN_TEXT_CONTENT_TYPE);
      return;
    }

    if (!bridge.isCodeValid(lang)) {
      res.status = httplib::StatusCode::BadRequest_400;
      res.set_content(std::format("'{}' is not a valid language code", lang),
                      PLAIN_TEXT_CONTENT_TYPE);
      return;
    }

    StringBuffer s;
    Writer<StringBuffer> writer(s);
    try {
      writer.StartObject();
      writer.Key("transliteration");
      writer.String(bridge.transliterate(text, lang).c_str());
      writer.EndObject();
      res.set_content(s.GetString(), JSON_CONTENT_TYPE);
    } catch (const std::runtime_error) {
      res.status = httplib::StatusCode::InternalServerError_500;
      res.set_content("Transliteration failed", PLAIN_TEXT_CONTENT_TYPE);
    }
  });

  svr.Get("/", [&](const httplib::Request &req, httplib::Response &res) {
    res.set_file_content(std::string(ASSETS_PATH) + "/index.html",
                         HTML_CONTENT_TYPE);
  });

  std::cout << "Server is running on http://localhost:9107" << std::endl;
  svr.listen("0.0.0.0", 9107);
}
