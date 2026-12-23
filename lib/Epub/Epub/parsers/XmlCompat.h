#pragma once

// What hand-made ("精排") and HTML-derived EPUB files need from expat beyond strict XML, shared by
// the chapter, nav, NCX and OPF parsers. Header-only (the SiFli build lists its sources).
//
// - HTML named entities (&nbsp; &mdash; &ldquo; ...) that no DTD declares. Expat hands an undeclared
//   entity to the default handler only when the document names an external DTD (a DOCTYPE with a
//   PUBLIC or SYSTEM identifier); otherwise it is a fatal "undefined entity" and the chapter did not
//   load. EPUB 3 writes <!DOCTYPE html>, and many files have no DOCTYPE at all. PrologFeeder rewrites
//   the prolog of the first bytes so the document names the XHTML 1.1 DTD (nothing is fetched: no
//   external entity handler is set), and expandHtmlEntities<> turns what reaches the default handler
//   into text. A lowercase <!doctype ...> (an HTML habit, a syntax error in XML) is fixed on the way,
//   and standalone="yes" (which makes undeclared entities fatal again) becomes "no".
// - GBK / GB2312 / CP936 documents (early Chinese EPUB tools): expat knows only UTF-8, UTF-16,
//   ISO-8859-1 and US-ASCII. unknownEncoding() maps the GBK two-byte area through lib/Txt's GBK table.
//   GB18030's four-byte sequences are not supported (expat needs one length per lead byte).

#include <expat.h>

#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include <TxtEncoding.h>

#include "Epub/htmlEntities.h"

namespace xmlcompat {

inline constexpr char kXhtmlExternalId[] =
    "PUBLIC \"-//W3C//DTD XHTML 1.1//EN\" \"http://www.w3.org/TR/xhtml11/DTD/xhtml11.dtd\"";
// The prolog (declaration, comments, DOCTYPE) must fit in this many bytes before the root element;
// past it the document is parsed as it is.
inline constexpr size_t kMaxPrologBytes = 4096;

namespace detail {
inline bool startsWith(std::string_view s, const size_t at, std::string_view prefix, const bool ignoreCase = false) {
  if (at > s.size() || s.size() - at < prefix.size()) return false;
  for (size_t i = 0; i < prefix.size(); i++) {
    const char a = s[at + i];
    const char b = prefix[i];
    if (ignoreCase ? std::tolower(static_cast<unsigned char>(a)) != std::tolower(static_cast<unsigned char>(b))
                   : a != b)
      return false;
  }
  return true;
}
inline bool equalsIgnoreCase(const char* a, const char* b) {
  const std::string_view sa(a);
  return sa.size() == strlen(b) && startsWith(sa, 0, b, true);
}
inline bool isSpace(const char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
inline bool isNameChar(const char c) {
  return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == ':' || c == '-' || c == '.' ||
         static_cast<unsigned char>(c) >= 0x80;
}
inline bool isNameStart(const char c) {
  return std::isalpha(static_cast<unsigned char>(c)) || c == '_' || c == ':' || static_cast<unsigned char>(c) >= 0x80;
}
}  // namespace detail

// The document prolog as far as `head` holds it.
struct Prolog {
  enum class State : uint8_t { NeedMore, Root, Unusable } state = State::NeedMore;
  size_t declStart = std::string_view::npos, declEnd = 0;        // <?xml ... ?>
  size_t doctypeStart = std::string_view::npos, doctypeEnd = 0;  // <!DOCTYPE ... > (end: after '>')
  size_t root = 0;                                                // '<' of the root element
  std::string_view rootName;
};

inline Prolog scanProlog(std::string_view head) {
  using detail::isSpace;
  using detail::startsWith;
  Prolog p;
  size_t i = 0;
  if (startsWith(head, 0, "\xEF\xBB\xBF")) i = 3;
  if (head.size() >= 2 && (static_cast<uint8_t>(head[0]) == 0xFF || static_cast<uint8_t>(head[0]) == 0xFE ||
                           head[0] == '\0' || head[1] == '\0')) {
    p.state = Prolog::State::Unusable;  // UTF-16: left to expat as it is
    return p;
  }
  while (true) {
    while (i < head.size() && isSpace(head[i])) i++;
    if (i >= head.size()) return p;
    if (head[i] != '<') {
      p.state = Prolog::State::Unusable;
      return p;
    }
    if (i + 1 >= head.size()) return p;
    if (startsWith(head, i, "<?")) {
      const size_t end = head.find("?>", i + 2);
      if (end == std::string_view::npos) return p;
      if (startsWith(head, i, "<?xml") && p.declStart == std::string_view::npos) {
        p.declStart = i;
        p.declEnd = end + 2;
      }
      i = end + 2;
      continue;
    }
    if (startsWith(head, i, "<!--")) {
      const size_t end = head.find("-->", i + 4);
      if (end == std::string_view::npos) return p;
      i = end + 3;
      continue;
    }
    if (startsWith(head, i, "<!DOCTYPE", true)) {
      // Up to the '>' outside quotes and outside an internal subset [ ... ].
      size_t j = i + 9;
      int bracket = 0;
      char quote = 0;
      for (; j < head.size(); j++) {
        const char c = head[j];
        if (quote) {
          if (c == quote) quote = 0;
        } else if (c == '"' || c == '\'') {
          quote = c;
        } else if (c == '[') {
          bracket++;
        } else if (c == ']') {
          bracket--;
        } else if (c == '>' && bracket <= 0) {
          break;
        }
      }
      if (j >= head.size()) return p;
      p.doctypeStart = i;
      p.doctypeEnd = j + 1;
      i = j + 1;
      continue;
    }
    if (startsWith(head, i, "<!")) {
      p.state = Prolog::State::Unusable;
      return p;
    }
    if (!detail::isNameStart(head[i + 1])) {
      p.state = Prolog::State::Unusable;
      return p;
    }
    size_t j = i + 1;
    while (j < head.size() && detail::isNameChar(head[j])) j++;
    if (j >= head.size()) return p;  // the name may go on in the next bytes
    p.state = Prolog::State::Root;
    p.root = i;
    p.rootName = head.substr(i + 1, j - i - 1);
    return p;
  }
}

// `head` with its prolog made to name the XHTML DTD (see the top of this file). `prolog` must be a
// Root scan of `head`.
inline std::string rewriteProlog(std::string_view head, const Prolog& prolog) {
  using detail::isSpace;
  std::string out;
  out.reserve(head.size() + sizeof(kXhtmlExternalId) + 32);
  size_t copied = 0;
  // standalone="yes" makes undeclared entities fatal even with an external DTD.
  if (prolog.declStart != std::string_view::npos) {
    const std::string_view decl = head.substr(prolog.declStart, prolog.declEnd - prolog.declStart);
    const size_t at = decl.find("standalone");
    if (at != std::string_view::npos) {
      size_t v = decl.find_first_of("\"'", at);
      if (v != std::string_view::npos && detail::startsWith(decl, v + 1, "yes")) {
        out.append(head.substr(0, prolog.declStart + v + 1));
        out.append("no");
        copied = prolog.declStart + v + 4;
      }
    }
  }
  if (prolog.doctypeStart != std::string_view::npos) {
    out.append(head.substr(copied, prolog.doctypeStart - copied));
    out.append("<!DOCTYPE");
    size_t i = prolog.doctypeStart + 9;
    const size_t nameStart = i;
    while (i < prolog.doctypeEnd && isSpace(head[i])) i++;
    while (i < prolog.doctypeEnd && detail::isNameChar(head[i])) i++;
    out.append(head.substr(nameStart, i - nameStart));
    size_t k = i;
    while (k < prolog.doctypeEnd && isSpace(head[k])) k++;
    const bool hasExternalId = detail::startsWith(head, k, "PUBLIC", true) || detail::startsWith(head, k, "SYSTEM", true);
    if (!hasExternalId) {
      out.push_back(' ');
      out.append(kXhtmlExternalId);
    }
    copied = i;
  } else {
    out.append(head.substr(copied, prolog.root - copied));
    out.append("<!DOCTYPE ");
    out.append(prolog.rootName);
    out.push_back(' ');
    out.append(kXhtmlExternalId);
    out.append(">");
    copied = prolog.root;
  }
  out.append(head.substr(copied));
  return out;
}

// Feeds expat, holding the first bytes until the root element shows so the prolog can be rewritten,
// then passing everything through. One per document.
class PrologFeeder {
 public:
  // Like XML_Parse: XML_STATUS_OK while the prolog is still being collected.
  enum XML_Status feed(XML_Parser parser, const char* data, const size_t len, const bool isFinal) {
    if (done_) return XML_Parse(parser, data, static_cast<int>(len), isFinal);
    head_.append(data, len);
    const Prolog prolog = scanProlog(head_);
    if (prolog.state == Prolog::State::NeedMore && !isFinal && head_.size() < kMaxPrologBytes) return XML_STATUS_OK;
    done_ = true;
    std::string bytes = prolog.state == Prolog::State::Root ? rewriteProlog(head_, prolog) : std::move(head_);
    head_ = std::string();
    return XML_Parse(parser, bytes.data(), static_cast<int>(bytes.size()), isFinal);
  }
  // The prolog has been handled: the caller may feed expat's own buffer directly again.
  bool passthrough() const { return done_; }

 private:
  std::string head_;
  bool done_ = false;
};

// XML_SetDefaultHandlerExpand target: an HTML named entity the document never declared becomes its
// text for `CharacterData`; the rest of what the default handler sees is markup and is dropped.
template <XML_CharacterDataHandler CharacterData>
void XMLCALL expandHtmlEntities(void* user, const XML_Char* s, const int len) {
  if (len < 3 || s[0] != '&' || s[len - 1] != ';') return;
  if (const char* utf8 = lookupHtmlEntity(s, static_cast<size_t>(len))) {
    CharacterData(user, utf8, static_cast<int>(strlen(utf8)));
  }
}

inline int XMLCALL gbkConvert(void*, const char* s) {
  uint32_t cp = 0;
  const auto* bytes = reinterpret_cast<const uint8_t*>(s);
  if (txt::decodeOne(txt::Encoding::Gb18030, bytes, 2, true, cp) != 2 || cp > 0xFFFF) return 0xFFFD;
  return static_cast<int>(cp);
}

// XML_SetUnknownEncodingHandler target for GBK and its subsets.
inline int XMLCALL unknownEncoding(void*, const XML_Char* name, XML_Encoding* info) {
  static constexpr const char* kGbk[] = {"gbk", "gb2312", "gb_2312-80", "gb18030", "cp936", "x-gbk", "windows-936",
                                         "ms936", "euc-cn", "x-euc-cn", "csgb2312"};
  bool gbk = false;
  for (const char* candidate : kGbk) {
    if (name && detail::equalsIgnoreCase(name, candidate)) gbk = true;
  }
  if (!gbk) return XML_STATUS_ERROR;
  for (int b = 0; b < 0x80; b++) info->map[b] = b;
  info->map[0x80] = 0x20AC;  // CP936's euro sign
  for (int b = 0x81; b <= 0xFE; b++) info->map[b] = -2;
  info->map[0xFF] = -1;
  info->data = nullptr;
  info->convert = gbkConvert;
  info->release = nullptr;
  return XML_STATUS_OK;
}

// Everything above on a fresh parser: the encoding handler here; the entity default handler with the
// parser's own character-data callback (expandHtmlEntities<...>).
inline void setUnknownEncodings(XML_Parser parser) { XML_SetUnknownEncodingHandler(parser, unknownEncoding, nullptr); }

// Streaming HTML-to-XHTML repair fallback, invoked only when strict Expat rejects a malformed
// chapter (e.g. unclosed inline <span ...> across </p>, stray closing tags, unclosed HTML void
// tags like <br>/<img>/<hr>, duplicate or unquoted attributes, bare '&' or '<', or illegal XML
// control bytes). Uses ~2 KB RAM total (fixed state + bounded open-tag stack).
class HtmlRepairer {
 public:
  template <typename EmitFn>
  void feed(const char* data, size_t len, EmitFn&& emit) {
    for (size_t i = 0; i < len; ++i) {
      const unsigned char uc = static_cast<unsigned char>(data[i]);
      // Strip XML 1.0 illegal control characters (keep TAB, LF, CR).
      if (uc < 0x20 && uc != '\t' && uc != '\n' && uc != '\r') continue;
      step(static_cast<char>(uc), emit);
    }
  }

  template <typename EmitFn>
  void finish(EmitFn&& emit) {
    if (state_ == State::Text) {
      flushPendingAmp(emit);
    } else if (state_ == State::TagOpen) {
      emitStr("&lt;", emit);
    } else if (state_ == State::InTag) {
      // Truncated tag at EOF: drop incomplete markup rather than emitting invalid XML.
      buf_.clear();
    } else if (state_ == State::InComment) {
      emitStr("-->", emit);
    } else if (state_ == State::InCdata) {
      emitStr("]]>", emit);
    }
    state_ = State::Text;
    rawTag_.clear();
    // Close every still-open tag in reverse order so the output is strictly well-formed XML.
    while (!stack_.empty()) {
      emitStr("</", emit);
      emitStr(stack_.back(), emit);
      emitChar('>', emit);
      stack_.pop_back();
    }
  }

 private:
  static constexpr size_t kMaxStackDepth = 64;
  static constexpr size_t kMaxTagBuf = 4096;

  enum class State : uint8_t { Text, TagOpen, InTag, InComment, InCdata, InPi, InDoctype };

  State state_ = State::Text;
  std::string buf_;
  std::string ampBuf_;
  std::string rawTag_;  // non-empty inside <script> / <style> (escape '<' and '&' until </rawTag>)
  std::vector<std::string> stack_;
  char tagQuote_ = 0;
  int doctypeBracket_ = 0;
  bool seenRoot_ = false;
  bool rootClosed_ = false;

  template <typename EmitFn>
  static void emitChar(char c, EmitFn&& emit) {
    emit(&c, 1);
  }
  template <typename EmitFn>
  static void emitStr(std::string_view s, EmitFn&& emit) {
    if (!s.empty()) emit(s.data(), s.size());
  }

  static bool isVoidTag(std::string_view name) {
    static constexpr const char* kVoid[] = {"area", "base",  "br",   "col",   "embed",  "hr",    "img",
                                            "input", "link", "meta", "param", "source", "track", "wbr"};
    for (const char* v : kVoid) {
      if (detail::equalsIgnoreCase(std::string(name).c_str(), v)) return true;
    }
    return false;
  }

  static bool isInlineTag(std::string_view name) {
    static constexpr const char* kInline[] = {"span", "a",    "b",     "i",     "em",   "strong", "u",   "s",
                                              "del",  "ins",  "small", "big",   "sub",  "sup",    "code",
                                              "font", "mark", "ruby",  "rt",    "rp",   "abbr",   "cite"};
    for (const char* v : kInline) {
      if (detail::equalsIgnoreCase(std::string(name).c_str(), v)) return true;
    }
    return false;
  }

  static bool isRawTextTag(std::string_view name) {
    return detail::equalsIgnoreCase(std::string(name).c_str(), "style") ||
           detail::equalsIgnoreCase(std::string(name).c_str(), "script");
  }

  static bool validEntityBody(std::string_view body) {
    if (body.empty() || body.size() > 16) return false;
    if (body[0] == '#') {
      if (body.size() < 2) return false;
      if (body[1] == 'x' || body[1] == 'X') {
        if (body.size() < 3) return false;
        for (size_t i = 2; i < body.size(); ++i) {
          if (!std::isxdigit(static_cast<unsigned char>(body[i]))) return false;
        }
        return true;
      }
      for (size_t i = 1; i < body.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(body[i]))) return false;
      }
      return true;
    }
    if (!std::isalpha(static_cast<unsigned char>(body[0]))) return false;
    for (size_t i = 1; i < body.size(); ++i) {
      if (!std::isalnum(static_cast<unsigned char>(body[i]))) return false;
    }
    return true;
  }

  template <typename EmitFn>
  void flushPendingAmp(EmitFn&& emit) {
    if (ampBuf_.empty()) return;
    emitStr("&amp;", emit);
    if (ampBuf_.size() > 1) emitStr(std::string_view(ampBuf_).substr(1), emit);
    ampBuf_.clear();
  }

  template <typename EmitFn>
  void emitEscapedTextChar(char c, EmitFn&& emit) {
    if (!ampBuf_.empty()) {
      if (c == ';') {
        const std::string_view body(ampBuf_.data() + 1, ampBuf_.size() - 1);
        if (validEntityBody(body)) {
          emitStr(ampBuf_, emit);
          emitChar(';', emit);
          ampBuf_.clear();
          return;
        }
        flushPendingAmp(emit);
        emitChar(';', emit);
        return;
      }
      if (ampBuf_.size() < 20 && (std::isalnum(static_cast<unsigned char>(c)) || c == '#')) {
        ampBuf_.push_back(c);
        return;
      }
      flushPendingAmp(emit);
      // fall through to process `c` normally
    }
    if (c == '&') {
      ampBuf_.assign(1, '&');
    } else if (c == '<') {
      emitStr("&lt;", emit);
    } else {
      emitChar(c, emit);
    }
  }

  template <typename EmitFn>
  void closeTagByName(std::string_view rawName, EmitFn&& emit) {
    if (rawName.empty() || stack_.empty()) return;
    // Find the deepest matching open tag (case-insensitive).
    size_t match = stack_.size();
    for (size_t i = stack_.size(); i > 0; --i) {
      if (stack_[i - 1].size() == rawName.size() &&
          detail::startsWith(stack_[i - 1], 0, rawName, true)) {
        match = i - 1;
        break;
      }
    }
    // Stray closing tag with no matching opener: drop it.
    if (match == stack_.size()) return;
    // Never prematurely close the root element while non-root content remains unless explicitly matched.
    while (stack_.size() > match) {
      emitStr("</", emit);
      emitStr(stack_.back(), emit);
      emitChar('>', emit);
      stack_.pop_back();
    }
    if (stack_.empty() && seenRoot_ && detail::equalsIgnoreCase(std::string(rawName).c_str(), "html")) {
      rootClosed_ = true;
    }
  }

  template <typename EmitFn>
  void processEndTag(std::string_view inner, EmitFn&& emit) {
    // inner starts right after "</"
    size_t i = 0;
    while (i < inner.size() && detail::isSpace(inner[i])) ++i;
    const size_t start = i;
    while (i < inner.size() && detail::isNameChar(inner[i])) ++i;
    const std::string_view name = inner.substr(start, i - start);
    if (name.empty()) return;
    if (!rawTag_.empty()) {
      if (name.size() == rawTag_.size() && detail::startsWith(rawTag_, 0, name, true)) {
        rawTag_.clear();
        closeTagByName(name, emit);
      } else {
        emitStr("&lt;/", emit);
        emitStr(inner, emit);
        emitStr("&gt;", emit);
      }
      return;
    }
    if (isVoidTag(name)) return;  // Ignore stray </br>, </img>, etc.
    closeTagByName(name, emit);
  }

  template <typename EmitFn>
  void processStartTag(std::string_view inner, EmitFn&& emit) {
    if (rootClosed_) return;  // Ignore trailing markup after root closed.
    size_t i = 0;
    while (i < inner.size() && detail::isSpace(inner[i])) ++i;
    const size_t nameStart = i;
    while (i < inner.size() && detail::isNameChar(inner[i])) ++i;
    if (i == nameStart) return;
    const std::string_view name = inner.substr(nameStart, i - nameStart);

    // Trim trailing whitespace and detect self-closing '/>'.
    size_t end = inner.size();
    while (end > i && detail::isSpace(inner[end - 1])) --end;
    bool selfClose = false;
    if (end > i && inner[end - 1] == '/') {
      selfClose = true;
      --end;
    }
    const bool voidElem = isVoidTag(name);
    if (voidElem) selfClose = true;

    // Implicit HTML <p> auto-close: if a <p> opens while another <p> is open with only inline tags above it.
    if (detail::equalsIgnoreCase(std::string(name).c_str(), "p")) {
      size_t pIdx = stack_.size();
      for (size_t k = stack_.size(); k > 0; --k) {
        if (detail::equalsIgnoreCase(stack_[k - 1].c_str(), "p")) {
          pIdx = k - 1;
          break;
        }
        if (!isInlineTag(stack_[k - 1])) break;
      }
      if (pIdx < stack_.size()) {
        while (stack_.size() > pIdx) {
          emitStr("</", emit);
          emitStr(stack_.back(), emit);
          emitChar('>', emit);
          stack_.pop_back();
        }
      }
    }

    // Parse & sanitize attributes: quote values, escape &/<, drop duplicate attribute names.
    std::string attrsOut;
    std::vector<std::string> seenAttrs;
    size_t p = i;
    while (p < end) {
      while (p < end && (detail::isSpace(inner[p]) || inner[p] == '/')) ++p;
      if (p >= end) break;
      const size_t aStart = p;
      if (!detail::isNameStart(inner[p])) {
        ++p;
        continue;
      }
      while (p < end && detail::isNameChar(inner[p])) ++p;
      const std::string_view attrName = inner.substr(aStart, p - aStart);
      while (p < end && detail::isSpace(inner[p])) ++p;

      std::string attrVal;
      if (p < end && inner[p] == '=') {
        ++p;
        while (p < end && detail::isSpace(inner[p])) ++p;
        if (p < end && (inner[p] == '"' || inner[p] == '\'')) {
          const char q = inner[p++];
          const size_t vStart = p;
          while (p < end && inner[p] != q) ++p;
          attrVal.assign(inner.data() + vStart, p - vStart);
          if (p < end && inner[p] == q) ++p;
        } else {
          const size_t vStart = p;
          while (p < end && !detail::isSpace(inner[p])) ++p;
          attrVal.assign(inner.data() + vStart, p - vStart);
        }
      } else {
        attrVal.assign(attrName.data(), attrName.size());  // HTML boolean attribute
      }

      // Deduplicate attribute names (Expat rejects duplicates).
      bool dup = false;
      for (const auto& existing : seenAttrs) {
        if (existing.size() == attrName.size() && detail::startsWith(existing, 0, attrName, false)) {
          dup = true;
          break;
        }
      }
      if (dup) continue;
      if (seenAttrs.size() < 24) seenAttrs.emplace_back(attrName);

      attrsOut.push_back(' ');
      attrsOut.append(attrName);
      attrsOut.append("=\"");
      for (size_t k = 0; k < attrVal.size(); ++k) {
        const char c = attrVal[k];
        if (c == '"') {
          attrsOut.append("&quot;");
        } else if (c == '<') {
          attrsOut.append("&lt;");
        } else if (c == '&') {
          // Keep valid entity references, escape bare '&'.
          const size_t semi = attrVal.find(';', k + 1);
          if (semi != std::string::npos && semi - k - 1 <= 16 &&
              validEntityBody(std::string_view(attrVal).substr(k + 1, semi - k - 1))) {
            attrsOut.push_back('&');
          } else {
            attrsOut.append("&amp;");
          }
        } else {
          attrsOut.push_back(c);
        }
      }
      attrsOut.push_back('"');
    }

    emitChar('<', emit);
    emitStr(name, emit);
    emitStr(attrsOut, emit);
    if (selfClose || stack_.size() >= kMaxStackDepth) {
      emitStr("/>", emit);
    } else {
      emitChar('>', emit);
      if (!seenRoot_) seenRoot_ = true;
      stack_.emplace_back(name);
      if (isRawTextTag(name)) rawTag_.assign(name);
    }
  }

  template <typename EmitFn>
  void step(char c, EmitFn&& emit) {
    switch (state_) {
      case State::Text:
        if (c == '<') {
          flushPendingAmp(emit);
          state_ = State::TagOpen;
          buf_.clear();
        } else {
          if (!rootClosed_) emitEscapedTextChar(c, emit);
        }
        return;

      case State::TagOpen:
        if (!rawTag_.empty()) {
          // Inside <style> or <script>, only "</..." can close it; everything else is text.
          if (c == '/') {
            buf_.assign(1, '/');
            state_ = State::InTag;
            tagQuote_ = 0;
          } else {
            emitStr("&lt;", emit);
            state_ = State::Text;
            step(c, emit);
          }
          return;
        }
        if (c == '!' || c == '?' || c == '/' || detail::isNameStart(c)) {
          buf_.assign(1, c);
          tagQuote_ = 0;
          doctypeBracket_ = 0;
          if (c == '?') {
            state_ = State::InPi;
          } else {
            state_ = State::InTag;
          }
        } else {
          // Bare '<' in text (e.g. "a < b" or "<3").
          if (!rootClosed_) emitStr("&lt;", emit);
          state_ = State::Text;
          step(c, emit);
        }
        return;

      case State::InPi:
        if (buf_.size() < kMaxTagBuf) buf_.push_back(c);
        if (c == '>' && buf_.size() >= 3 && buf_[buf_.size() - 2] == '?') {
          if (!rootClosed_) {
            emitChar('<', emit);
            emitStr(buf_, emit);
          }
          buf_.clear();
          state_ = State::Text;
        }
        return;

      case State::InComment:
        if (buf_.size() < kMaxTagBuf) buf_.push_back(c);
        if (c == '>' && buf_.size() >= 3 && buf_[buf_.size() - 2] == '-' && buf_[buf_.size() - 3] == '-') {
          // Drop comments cleanly (chapters do not render comments, and malformed "--" inside
          // comments causes Expat XML_ERROR_SYNTAX).
          buf_.clear();
          state_ = State::Text;
        }
        return;

      case State::InCdata:
        if (buf_.size() < kMaxTagBuf) buf_.push_back(c);
        if (c == '>' && buf_.size() >= 3 && buf_[buf_.size() - 2] == ']' && buf_[buf_.size() - 3] == ']') {
          if (!rootClosed_) {
            emitStr("<![CDATA[", emit);
            emitStr(buf_, emit);
          }
          buf_.clear();
          state_ = State::Text;
        }
        return;

      case State::InDoctype:
        if (buf_.size() < kMaxTagBuf) buf_.push_back(c);
        if (tagQuote_) {
          if (c == tagQuote_) tagQuote_ = 0;
        } else if (c == '"' || c == '\'') {
          tagQuote_ = c;
        } else if (c == '[') {
          ++doctypeBracket_;
        } else if (c == ']') {
          if (doctypeBracket_ > 0) --doctypeBracket_;
        } else if (c == '>' && doctypeBracket_ == 0) {
          if (!seenRoot_) {
            emitChar('<', emit);
            emitStr(buf_, emit);
          }
          buf_.clear();
          state_ = State::Text;
        }
        return;

      case State::InTag:
        if (buf_.size() < kMaxTagBuf) buf_.push_back(c);
        // Detect <!-- , <![CDATA[ , <!DOCTYPE early.
        if (buf_.size() == 3 && buf_ == "!--") {
          buf_.clear();
          state_ = State::InComment;
          return;
        }
        if (buf_.size() == 8 && buf_ == "![CDATA[") {
          buf_.clear();
          state_ = State::InCdata;
          return;
        }
        if (buf_.size() == 8 && detail::startsWith(buf_, 0, "!DOCTYPE", true)) {
          state_ = State::InDoctype;
          tagQuote_ = 0;
          doctypeBracket_ = 0;
          return;
        }
        if (tagQuote_) {
          if (c == tagQuote_) tagQuote_ = 0;
          return;
        }
        if (c == '"' || c == '\'') {
          tagQuote_ = c;
          return;
        }
        if (c == '<') {
          // Unclosed broken tag followed by another '<': escape the broken fragment and start fresh.
          if (!rootClosed_) {
            emitStr("&lt;", emit);
            for (char ch : buf_) {
              if (ch != '<') emitEscapedTextChar(ch, emit);
            }
            flushPendingAmp(emit);
          }
          buf_.clear();
          state_ = State::TagOpen;
          return;
        }
        if (c == '>') {
          // Drop the trailing '>'.
          if (!buf_.empty() && buf_.back() == '>') buf_.pop_back();
          if (!buf_.empty() && buf_[0] == '/') {
            processEndTag(std::string_view(buf_).substr(1), emit);
          } else if (!buf_.empty() && buf_[0] != '!') {
            processStartTag(buf_, emit);
          }
          buf_.clear();
          state_ = State::Text;
        }
        return;
    }
  }
};

}  // namespace xmlcompat
