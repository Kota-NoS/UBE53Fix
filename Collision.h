#pragma once
#include <windows.h>
#include <shlwapi.h>
#include <xmllite.h>
#include <wrl/client.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <fstream>
#include <vector>

namespace smpx {
using Tags = std::unordered_map<std::string, std::string>;
inline std::string ascii(const wchar_t *p, UINT n) {
    std::string s;
    if (!p || n > 256)
        return {};
    for (UINT i = 0; i < n; i++) {
        if (p[i] < 32 || p[i] > 126)
            return {};
        s += char(p[i]);
    }
    return s;
}
// XML is read from local bytes only. Do not load external resources or DTDs.
inline Tags parse(std::string_view data) {
    using Microsoft::WRL::ComPtr;
    if (data.empty() || data.size() > 4 * 1024 * 1024)
        return {};
    ComPtr<IStream> stream;
    stream.Attach(
        SHCreateMemStream(reinterpret_cast<const BYTE *>(data.data()), static_cast<UINT>(data.size())));
    ComPtr<IXmlReader> xml;
    if (!stream ||
        FAILED(
            CreateXmlReader(__uuidof(IXmlReader), reinterpret_cast<void **>(xml.GetAddressOf()), nullptr)) ||
        FAILED(xml->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit)) ||
        FAILED(xml->SetProperty(XmlReaderProperty_MaxElementDepth, 64)) ||
        FAILED(xml->SetInput(stream.Get())))
        return {};
    Tags tags;
    std::string name, tag;
    bool inTag = false, ambiguous = false, seenTag = false;
    XmlNodeType type;
    HRESULT result;
    while ((result = xml->Read(&type)) == S_OK) {
        UINT depth = 0, n = 0;
        const wchar_t *v = nullptr;
        if (FAILED(xml->GetDepth(&depth)))
            return {};
        if (type == XmlNodeType_EndElement && depth > 0)
            --depth;
        if (type == XmlNodeType_Element || type == XmlNodeType_EndElement) {
            if (FAILED(xml->GetQualifiedName(&v, &n)))
                return {};
            auto node = ascii(v, n);

            if (depth == 0 && node != "system")
                return {};
            if (depth == 1 && (node == "per-triangle-shape" || node == "per-vertex-shape")) {
                if (type == XmlNodeType_Element) {
                    name.clear();
                    tag.clear();
                    ambiguous = false;
                    seenTag = false;
                    inTag = false;
                    if (xml->IsEmptyElement())
                        continue;
                    if (xml->MoveToAttributeByName(L"name", nullptr) == S_OK) {
                        if (FAILED(xml->GetValue(&v, &n)))
                            return {};
                        name = ascii(v, n);
                        if (FAILED(xml->MoveToElement()))
                            return {};
                    }
                } else if (!name.empty()) {
                    // Vertex-based cloth is not proven to be a collision-only helper.
                    if (node == "per-vertex-shape")
                        tag = "vertex:" + tag;
                    if (!tags.emplace(name, ambiguous ? "" : tag).second)
                        tags[name].clear();
                    name.clear();
                    inTag = false;
                }
            } else if (depth == 2 && node == "tag" && !name.empty()) {
                if (type == XmlNodeType_Element) {
                    ambiguous |= seenTag;
                    seenTag = true;
                }
                inTag = type == XmlNodeType_Element && !xml->IsEmptyElement();
            } else if (inTag && depth > 2) {
                ambiguous = true;
            }
        } else if (inTag && depth == 3 && (type == XmlNodeType_Text || type == XmlNodeType_CDATA)) {
            if (FAILED(xml->GetValue(&v, &n)))
                return {};
            if (!tag.empty())
                ambiguous = true;
            tag = ascii(v, n);
            if (tag.empty())
                ambiguous = true;
        }
    }
    return result == S_FALSE ? tags : Tags{};
}
inline bool safe(std::string &s) {
    if (s.size() > 512)
        return false;
    for (char &c : s) {
        if (c == '/')
            c = '\\';
        if (static_cast<unsigned char>(c) < 32 || c == ':' || c == '*' || c == '?')
            return false;
        if (c >= 'A' && c <= 'Z')
            c += 32;
    }
    return s.starts_with("meshes\\") && s.ends_with(".xml") && s.find("..") == std::string::npos;
}
inline Tags load(const std::string &file) {
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in)
        return {};
    auto size = static_cast<std::int64_t>(in.tellg());
    if (size < 1 || size > 4 * 1024 * 1024)
        return {};
    in.seekg(0);
    std::string text(size, 0);
    if (!in.read(text.data(), size))
        return {};
    return parse(text);
}
inline bool helper(const Tags &tags, const std::string &name, bool noShader, bool verifiedBase = false) {
    if (!noShader)
        return false;
    auto it = tags.find(name);
    if (it == tags.end())
        return false;
    auto &t = it->second;
    return (name == "VirtualGround" && (t == "ground" || (verifiedBase && t == "Ground"))) ||
           (name == "VirtualBody" && t == "body") ||
           (name == "VB" && (t == "topcol" || t == "body" || t == "vbody")) ||
           (name == "skirtcol" && t == "skirtcol") || (name == "32ColBody" && t == "32ColBody") ||
           (name == "collision ft" && t == "cf");
}
} // namespace smpx
