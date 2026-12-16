#include "NarakuMapData.h"

#include <Windows.h>
#undef max
#undef min

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <string>

namespace
{
    // kCurrentMapVersion は k 現在 マップ Versionの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kCurrentMapVersion = 4;
    // 衝突判定 ボックス Role Nameを取得する。
    const char* GetCollisionBoxRoleName(NarakuMap::CollisionBoxRole role)
    {
        // (role) に応じて NarakuMap::CollisionBoxRole::Floor と NarakuMap::CollisionBoxRole::Wall と NarakuMap::CollisionBoxRole::Ceiling と 既定値 などの処理を振り分ける。
        switch (role)
        {
        case NarakuMap::CollisionBoxRole::Floor: return "floor";
        case NarakuMap::CollisionBoxRole::Wall: return "wall";
        case NarakuMap::CollisionBoxRole::Ceiling: return "ceiling";
        default: return "solid";
        }
    }

    // kAssetDirectoryRelativePath は k Asset Directory Relative パスを保持し、ResolveProjectRelativePath に渡すときに使う。
    const wchar_t* kAssetDirectoryRelativePath = L"Assets";
    // kMapDirectoryRelativePath は k マップ Directory Relative パスを保持し、処理結果として呼び出し元へ返す。
    const wchar_t* kMapDirectoryRelativePath = L"Assets\\Maps";
    // kDefaultMapPath は k 既定 マップ パスを保持し、処理結果として呼び出し元へ返す。
    const wchar_t* kDefaultMapPath = L"Assets\\Maps\\FirstLayer.json";
    // gCurrentMapPath は g 現在 マップ パスを保持し、処理結果として呼び出し元へ返す。
    std::wstring gCurrentMapPath = kDefaultMapPath;

    struct JsonValue
    {
        enum Type
        {
            TypeNull = 0,
            TypeBool,
            TypeNumber,
            TypeString,
            TypeArray,
            TypeObject
        };

        /// type は typeを保持し、条件を満たすか判定するために使う。
        Type type = TypeNull;
        /// boolValue は bool 値のフラグ。条件分岐の切り替えに使う。
        bool boolValue = false;
        /// numberValue は number 値を保持し、処理結果として呼び出し元へ返す。
        double numberValue = 0.0;
        /// stringValue は string 値を保持し、処理結果として呼び出し元へ返す。
        std::string stringValue;
        /// arrayValue は array 値を保持し、reserve に渡すときに使う。
        std::vector<JsonValue> arrayValue;
        /// objectValue は オブジェクト 値を保持し、条件を満たすか判定するために使う。
        std::map<std::string, JsonValue> objectValue;
    };

    // Hex Digit 値を処理する。
    int HexDigitValue(char c)
    {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return -1;
    }

    // Utf8 Code 地点を末尾に追加する。
    void AppendUtf8CodePoint(std::string& outText, unsigned int codePoint)
    {
        if (codePoint <= 0x7F)
        {
            outText.push_back(static_cast<char>(codePoint));
        }
        else if (codePoint <= 0x7FF)
        {
            outText.push_back(static_cast<char>(0xC0 | ((codePoint >> 6) & 0x1F)));
            outText.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        }
        else if (codePoint <= 0xFFFF)
        {
            outText.push_back(static_cast<char>(0xE0 | ((codePoint >> 12) & 0x0F)));
            outText.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            outText.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        }
        else
        {
            outText.push_back(static_cast<char>(0xF0 | ((codePoint >> 18) & 0x07)));
            outText.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
            outText.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            outText.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        }
    }

    class JsonParser
    {
    public:
        // JsonParserを処理する。
        explicit JsonParser(const std::string& text)
            : m_text(text)
        {
        }

        // Parse の条件を判定して結果を返す。
        bool Parse(JsonValue& outValue)
        {
            SkipWs();

            if (!ParseValue(outValue)) return false;
            SkipWs();
            return m_pos == m_text.size();
        }

    private:
        // SkipWsを処理する。
        void SkipWs()
        {
            // 条件 (m_pos < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_pos]))) を満たす間繰り返す。
            while (m_pos < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_pos])))
            {
                ++m_pos;
            }
        }

        // Match の条件を判定して結果を返す。
        bool Match(const char* literal)
        {
            // len は length から取得した len。後続処理を続けられるか判定するために使う。
            const size_t len = std::char_traits<char>::length(literal);

            if (m_text.compare(m_pos, len, literal) != 0) return false;
            m_pos += len;
            return true;
        }

        // 値を解析する。
        bool ParseValue(JsonValue& outValue)
        {
            SkipWs();

            if (m_pos >= m_text.size()) return false;
            // c は cを保持し、条件を満たすか判定するために使う。
            const char c = m_text[m_pos];

            if (c == '{') return ParseObject(outValue);
            if (c == '[') return ParseArray(outValue);
            if (c == '"')
            {
                outValue.type = JsonValue::TypeString;
                return ParseString(outValue.stringValue);
            }

            if (c == '-' || (c >= '0' && c <= '9'))
            {
                outValue.type = JsonValue::TypeNumber;
                return ParseNumber(outValue.numberValue);
            }

            if (Match("true"))
            {
                outValue.type = JsonValue::TypeBool;
                outValue.boolValue = true;
                return true;
            }

            if (Match("false"))
            {
                outValue.type = JsonValue::TypeBool;
                outValue.boolValue = false;
                return true;
            }

            if (Match("null"))
            {
                outValue.type = JsonValue::TypeNull;
                return true;
            }

            return false;
        }

        // オブジェクトを解析する。
        bool ParseObject(JsonValue& outValue)
        {
            if (m_text[m_pos] != '{') return false;
            ++m_pos;
            outValue.type = JsonValue::TypeObject;
            outValue.objectValue.clear();
            SkipWs();

            if (m_pos < m_text.size() && m_text[m_pos] == '}')
            {
                ++m_pos;
                return true;
            }

            // 条件 (m_pos < m_text.size()) を満たす間繰り返す。各回で SkipWsを処理する。outValue.objectValue[key]を更新する。
            while (m_pos < m_text.size())
            {
                SkipWs();
                // key は キーを保持し、配列や一覧の参照位置を指定する。
                std::string key;

                if (!ParseString(key)) return false;
                SkipWs();

                if (m_pos >= m_text.size() || m_text[m_pos] != ':') return false;
                ++m_pos;
                // value は 値を保持し、条件を満たすか判定するために使う。
                JsonValue value;

                if (!ParseValue(value)) return false;
                outValue.objectValue[key] = value;
                SkipWs();

                if (m_pos >= m_text.size()) return false;
                if (m_text[m_pos] == '}')
                {
                    ++m_pos;
                    return true;
                }

                if (m_text[m_pos] != ',') return false;
                ++m_pos;
            }

            return false;
        }

        // Arrayを解析する。
        bool ParseArray(JsonValue& outValue)
        {
            if (m_text[m_pos] != '[') return false;
            ++m_pos;
            outValue.type = JsonValue::TypeArray;
            outValue.arrayValue.clear();
            SkipWs();

            if (m_pos < m_text.size() && m_text[m_pos] == ']')
            {
                ++m_pos;
                return true;
            }

            // 条件 (m_pos < m_text.size()) を満たす間繰り返す。各回で push_backを処理する。SkipWsを処理する。
            while (m_pos < m_text.size())
            {
                // value は 値を保持し、条件を満たすか判定するために使う。
                JsonValue value;

                if (!ParseValue(value)) return false;
                outValue.arrayValue.push_back(value);
                SkipWs();

                if (m_pos >= m_text.size()) return false;
                if (m_text[m_pos] == ']')
                {
                    ++m_pos;
                    return true;
                }

                if (m_text[m_pos] != ',') return false;
                ++m_pos;
            }

            return false;
        }

        // Stringを解析する。
        bool ParseString(std::string& outText)
        {
            if (m_text[m_pos] != '"') return false;
            ++m_pos;
            outText.clear();

            // 条件 (m_pos < m_text.size()) を満たす間繰り返す。各回で push_backを処理する。code 地点を更新する。
            while (m_pos < m_text.size())
            {
                // c は cを保持し、条件を満たすか判定するために使う。
                const char c = m_text[m_pos++];

                if (c == '"')
                {
                    return true;
                }

                if (c == '\\')
                {
                    if (m_pos >= m_text.size()) return false;
                    // escape は escapeを保持し、条件を満たすか判定するために使う。
                    const char escape = m_text[m_pos++];

                    // (escape) に応じて '"' と '\\' と '/' と 'b' と 'f' などの処理を振り分ける。
                    switch (escape)
                    {
                    case '"': outText.push_back('"'); break;
                    case '\\': outText.push_back('\\'); break;
                    case '/': outText.push_back('/'); break;
                    case 'b': outText.push_back('\b'); break;
                    case 'f': outText.push_back('\f'); break;
                    case 'n': outText.push_back('\n'); break;
                    case 'r': outText.push_back('\r'); break;
                    case 't': outText.push_back('\t'); break;
                    case 'u':
                    {
                        if (m_pos + 4 > m_text.size()) return false;
                        // codePoint は code 地点を保持し、AppendUtf8CodePoint に渡すときに使う。
                        unsigned int codePoint = 0;

                        // iが4未満の範囲を順に処理する。各回で code 地点を更新する。
                        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
                        for (int i = 0; i < 4; ++i)
                        {
                            // digit は HexDigitValue から取得した digit。後続処理を続けられるか判定するために使う。
                            const int digit = HexDigitValue(m_text[m_pos + i]);

                            if (digit < 0) return false;
                            codePoint = (codePoint << 4) | static_cast<unsigned int>(digit);
                        }

                        m_pos += 4;
                        AppendUtf8CodePoint(outText, codePoint);
                        break;
                    }

                    default:
                        return false;
                    }

                    continue;
                }

                outText.push_back(c);
            }

            return false;
        }

        // Numberを解析する。
        bool ParseNumber(double& outNumber)
        {
            // start は 開始を保持し、strtod に渡すときに使う。
            const size_t start = m_pos;

            if (m_text[m_pos] == '-') ++m_pos;
            // 条件 (m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) を満たす間繰り返す。
            while (m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) ++m_pos;
            if (m_pos < m_text.size() && m_text[m_pos] == '.')
            {
                ++m_pos;

                // 条件 (m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) を満たす間繰り返す。
                while (m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) ++m_pos;
            }

            if (m_pos < m_text.size() && (m_text[m_pos] == 'e' || m_text[m_pos] == 'E'))
            {
                ++m_pos;

                if (m_pos < m_text.size() && (m_text[m_pos] == '+' || m_text[m_pos] == '-')) ++m_pos;
                // 条件 (m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) を満たす間繰り返す。
                while (m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) ++m_pos;
            }

            outNumber = std::strtod(m_text.c_str() + start, nullptr);
            return true;
        }

        const std::string& m_text;
        /// m_pos は 位置を保持し、配列や一覧の参照位置を指定する。
        size_t m_pos = 0;
    };

    // Whole ファイルを読み取る。
    bool ReadWholeFile(const wchar_t* path, std::string& outText)
    {
        // fp は fpを保持し、条件を満たすか判定するために使う。
        FILE* fp = nullptr;

        if (_wfopen_s(&fp, path, L"rb") != 0 || !fp)
        {
            return false;
        }

        // fseekを処理する。
        std::fseek(fp, 0, SEEK_END);
        // size は ftell から取得した サイズ。resize に渡すときに使う。
        const long size = std::ftell(fp);
        std::fseek(fp, 0, SEEK_SET);
        outText.resize(size > 0 ? static_cast<size_t>(size) : 0);

        if (!outText.empty())
        {
            std::fread(&outText[0], 1, outText.size(), fp);
        }

        std::fclose(fp);
        return true;
    }

    // Whole ファイルを書き出す。
    bool WriteWholeFile(const wchar_t* path, const std::string& text)
    {
        // fp は fpを保持し、条件を満たすか判定するために使う。
        FILE* fp = nullptr;

        if (_wfopen_s(&fp, path, L"wb") != 0 || !fp)
        {
            return false;
        }

        // 条件 (!text.empty()) を確認する。
        if (!text.empty())
        {
            std::fwrite(text.data(), 1, text.size(), fp);
        }

        std::fclose(fp);
        return true;
    }

    // Project Relative パスを解決する。
    std::wstring ResolveProjectRelativePath(const wchar_t* relativePath)
    {
        return relativePath != nullptr ? relativePath : L"";
    }

    // Directory_Wを作成する。
    void EnsureMapDirectories()
    {
        // assetsDirectory は ResolveProjectRelativePath から取得した assetsDirectory。CreateDirectoryW に渡すときに使う。
        const std::wstring assetsDirectory = ResolveProjectRelativePath(kAssetDirectoryRelativePath);
        // mapsDirectory は ResolveProjectRelativePath から取得した mapsDirectory。CreateDirectoryW に渡すときに使う。
        const std::wstring mapsDirectory = ResolveProjectRelativePath(kMapDirectoryRelativePath);
        ::CreateDirectoryW(assetsDirectory.c_str(), nullptr);
        ::CreateDirectoryW(mapsDirectory.c_str(), nullptr);
    }

    // ファイル Name Partを取得する。
    std::wstring GetFileNamePart(const wchar_t* path)
    {
        if (path == nullptr || path[0] == L'\0')
        {
            return L"";
        }

        // full パスを用意する。
        const std::wstring fullPath(path);
        // slashPos は find_last_of から取得した slash 位置。処理結果として呼び出し元に返す。
        const size_t slashPos = fullPath.find_last_of(L"\\/");
        return (slashPos == std::wstring::npos) ? fullPath : fullPath.substr(slashPos + 1);
    }

    // ファイル Nameを更新する。chを更新する。
    std::wstring SanitizeMapFileName(std::wstring fileName)
    {
        if (fileName.empty())
        {
            fileName = L"FirstLayer.json";
        }

        // ファイル Nameの要素数分を順に処理する。各回で chを更新する。
        for (wchar_t& ch : fileName)
        {
            // invalid は invalidのフラグ。条件分岐の切り替えに使う。
            const bool invalid =
                ch == L'<' || ch == L'>' || ch == L':' || ch == L'"' ||
                ch == L'/' || ch == L'\\' || ch == L'|' || ch == L'?' ||
                ch == L'*' || ch < 0x20;
            if (invalid)
            {
                ch = L'_';
            }
        }

        // extensionを用意する。
        // extension は extensionを保持し、条件を満たすか判定するために使う。
        const std::wstring extension = L".json";

        if (fileName.size() < extension.size() ||
            _wcsicmp(fileName.c_str() + fileName.size() - extension.size(), extension.c_str()) != 0)
        {
            fileName += extension;
        }

        // ファイル Nameを返す。
        return fileName;
    }

    // マップ パス Into Assetsを正規化する。
    std::wstring NormalizeMapPathIntoAssets(const wchar_t* path)
    {
        EnsureMapDirectories();

        // 条件 (path == nullptr || path[0] == L'\0') を確認する。
        if (path == nullptr || path[0] == L'\0')
        {
            return kDefaultMapPath;
        }

        // ファイル Nameを用意する。
        // fileName は SanitizeMapFileName から取得した ファイル 名前。処理結果として呼び出し元に返す。
        const std::wstring fileName = SanitizeMapFileName(GetFileNamePart(path));
        return std::wstring(kMapDirectoryRelativePath) + L"\\" + fileName;
    }

    // EnsureDirectoryTreeForFile の条件を判定して結果を返す。
    bool EnsureDirectoryTreeForFile(const wchar_t* filePath)
    {
        if (filePath == nullptr || filePath[0] == L'\0')
        {
            return false;
        }

        // 現在 パスを用意する。
        std::wstring currentPath(filePath);
        // lastSlash は find_last_of から取得した 末尾 Slash。後続処理を続けられるか判定するために使う。
        const size_t lastSlash = currentPath.find_last_of(L"\\/");

        if (lastSlash == std::wstring::npos)
        {
            return false;
        }

        // resizeを処理する。
        currentPath.resize(lastSlash);

        if (currentPath.empty())
        {
            return false;
        }

        // partial パスを用意する。
        // partialPath は partial パスを保持し、CreateDirectoryW に渡すときに使う。
        std::wstring partialPath;

        if (currentPath.size() >= 2 && currentPath[1] == L':')
        {
            partialPath.assign(currentPath.begin(), currentPath.begin() + 2);
        }

        // segment 開始を用意する。
        // segmentStart は segment 開始を保持し、配列や一覧の参照位置を指定する。
        size_t segmentStart = partialPath.empty() ? 0 : 2;

        // 条件 (segmentStart < currentPath.size()) を満たす間繰り返す。各回で push_backを処理する。appendを処理する。
        while (segmentStart < currentPath.size())
        {
            // 条件 (segmentStart < currentPath.size() && (currentPath[segmentStart] == L'\\' || curre など を満たす間繰り返す。各回で push_backを処理する。
            while (segmentStart < currentPath.size() &&
                   (currentPath[segmentStart] == L'\\' || currentPath[segmentStart] == L'/'))
            {
                partialPath.push_back(L'\\');
                ++segmentStart;
            }

            // segmentEndを用意する。
            // segmentEnd は segment 終了を保持し、配列や一覧の参照位置を指定する。
            size_t segmentEnd = segmentStart;

            // 条件 (segmentEnd < currentPath.size() && currentPath[segmentEnd] != L'\\' && currentPat など を満たす間繰り返す。
            while (segmentEnd < currentPath.size() &&
                   currentPath[segmentEnd] != L'\\' && currentPath[segmentEnd] != L'/')
            {
                ++segmentEnd;
            }

            // 条件 (segmentEnd > segmentStart) を確認する。
            if (segmentEnd > segmentStart)
            {
                partialPath.append(currentPath.substr(segmentStart, segmentEnd - segmentStart));
                ::CreateDirectoryW(partialPath.c_str(), nullptr);
            }

            // segment 開始を更新する。
            segmentStart = segmentEnd;
        }

        // trueを返す。
        return true;
    }

    // Indentを末尾に追加する。
    void AppendIndent(std::ostringstream& out, int indent)
    {
        // iがindent未満の範囲を順に処理する。
        for (int i = 0; i < indent; ++i)
        {
            out << "  ";
        }
    }

    template<typename T>
    bool GetObjectValue(const JsonValue& objectValue, const char* key, const T*& outValue);

    // オブジェクト Value<Json Value>を取得する。
    template<>
    bool GetObjectValue<JsonValue>(const JsonValue& objectValue, const char* key, const JsonValue*& outValue)
    {
        if (objectValue.type != JsonValue::TypeObject) return false;
        // it は find から取得した it。後続処理を続けられるか判定するために使う。
        auto it = objectValue.objectValue.find(key);

        if (it == objectValue.objectValue.end()) return false;
        outValue = &it->second;
        return true;
    }

    // Numberを取得する。
    bool GetNumber(const JsonValue& objectValue, const char* key, double& outNumber)
    {
        // value は 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* value = nullptr;

        if (!GetObjectValue<JsonValue>(objectValue, key, value)) return false;
        if (value->type != JsonValue::TypeNumber) return false;
        outNumber = value->numberValue;
        return true;
    }

    // Boolを取得する。
    bool GetBool(const JsonValue& objectValue, const char* key, bool& outBool)
    {
        // value は 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* value = nullptr;

        if (!GetObjectValue<JsonValue>(objectValue, key, value)) return false;
        if (value->type != JsonValue::TypeBool) return false;
        outBool = value->boolValue;
        return true;
    }

    // Stringを取得する。
    bool GetString(const JsonValue& objectValue, const char* key, std::string& outText)
    {
        // value は 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* value = nullptr;

        if (!GetObjectValue<JsonValue>(objectValue, key, value)) return false;
        if (value->type != JsonValue::TypeString) return false;
        outText = value->stringValue;
        return true;
    }

    // reserveを処理する。outTextを更新する。
    std::string EscapeJsonString(const std::string& text)
    {
        // outText は out テキストを保持し、処理結果として呼び出し元へ返す。
        std::string outText;
        outText.reserve(text.size());

        // textの要素数分を順に処理する。各回で outTextを更新する。push_backを処理する。
        for (char c : text)
        {
            // (c) に応じて '\\' と '"' と '\n' と '\r' と '\t' などの処理を振り分ける。
            switch (c)
            {
            case '\\': outText += "\\\\"; break;
            case '"': outText += "\\\""; break;
            case '\n': outText += "\\n"; break;
            case '\r': outText += "\\r"; break;
            case '\t': outText += "\\t"; break;
            default: outText.push_back(c); break;
            }
        }

        return outText;
    }
}

namespace NarakuMap
{
    namespace
    {
        // レイヤー 頂点 件数を取得する。
        int GetLayerVertexCount(const TerrainLayer& layer)
        {
            return std::max(0, layer.gridWidth) * std::max(0, layer.gridHeight);
        }

        // レイヤー セル 件数を取得する。
        int GetLayerCellCount(const TerrainLayer& layer)
        {
            // cellWidth は セル 幅を保持し、処理結果として呼び出し元へ返す。
            const int cellWidth = std::max(0, layer.gridWidth - 1);
            // cellHeight は セル 高さを保持し、処理結果として呼び出し元へ返す。
            const int cellHeight = std::max(0, layer.gridHeight - 1);
            return cellWidth * cellHeight;
        }

        // セル インデックス Validに該当するか判定する。
        bool IsCellIndexValid(const TerrainLayer& layer, int cellX, int cellZ)
        {
            return cellX >= 0 && cellZ >= 0 && cellX < layer.gridWidth - 1 && cellZ < layer.gridHeight - 1;
        }

        // レイヤー 地点を正規化する。
        void NormalizeLayerPoint(LayerPoint& point, const MapData& mapData, int fallbackLayerId)
        {
            if (FindLayerIndexById(mapData, point.layerId) < 0)
            {
                point.layerId = fallbackLayerId;
            }
        }

        // レイヤー 地点を末尾に追加する。
        void AppendLayerPoint(std::ostringstream& out, const char* name, const LayerPoint& point, int indent)
        {
            AppendIndent(out, indent);
            out << '"' << name << "\": { "
                << "\"x\": " << point.xz.x
                << ", \"z\": " << point.xz.z
                << ", \"layerId\": " << point.layerId << " }";
        }
    }

    // 既定 マップ パスを取得する。
    const wchar_t* GetDefaultMapPath()
    {
        return kDefaultMapPath;
    }

    // 現在 マップ パスを取得する。
    const wchar_t* GetCurrentMapPath()
    {
        return gCurrentMapPath.c_str();
    }

    // マップ パス For ファイル Systemを解決する。
    std::wstring ResolveMapPathForFileSystem(const wchar_t* path)
    {
        // relativePath は NormalizeMapPathIntoAssets から取得した relative パス。処理結果として呼び出し元に返す。
        const std::wstring relativePath = NormalizeMapPathIntoAssets(path);
        return ResolveProjectRelativePath(relativePath.c_str());
    }

    // 現在 マップ パスを設定する。
    void SetCurrentMapPath(const wchar_t* path)
    {
        if (path == nullptr || path[0] == L'\0')
        {
            gCurrentMapPath = kDefaultMapPath;
            return;
        }

        // g 現在 マップ パスを更新する。
        gCurrentMapPath = NormalizeMapPathIntoAssets(path);
    }


    // resizeを処理する。
    void EnsureLayerHeights(TerrainLayer& layer)
    {
        // count は GetLayerVertexCount から取得した 件数。後続処理を続けられるか判定するために使う。
        const int count = GetLayerVertexCount(layer);

        if (static_cast<int>(layer.heights.size()) != count)
        {
            layer.heights.resize(count, 0.0f);
        }
    }

    // resizeを処理する。
    void EnsureLayerVertexEnabled(TerrainLayer& layer)
    {
        // count は GetLayerVertexCount から取得した 件数。後続処理を続けられるか判定するために使う。
        const int count = GetLayerVertexCount(layer);

        if (static_cast<int>(layer.vertexEnabled.size()) != count)
        {
            layer.vertexEnabled.resize(count, 1u);
        }
    }

    // resizeを処理する。
    void EnsureLayerCellAttributes(TerrainLayer& layer)
    {
        // count は GetLayerCellCount から取得した 件数。後続処理を続けられるか判定するために使う。
        const int count = GetLayerCellCount(layer);

        if (static_cast<int>(layer.cellAttributeFlags.size()) != count)
        {
            layer.cellAttributeFlags.resize(count, CellAttributeNone);
        }
    }

    // resizeを処理する。
    void EnsureLayerCellGroundTextures(TerrainLayer& layer)
    {
        // count は GetLayerCellCount から取得した 件数。後続処理を続けられるか判定するために使う。
        const int count = GetLayerCellCount(layer);

        if (static_cast<int>(layer.cellGroundTextureIds.size()) != count)
        {
            layer.cellGroundTextureIds.resize(count, layer.groundTextureId);
        }
    }

    // 頂点 高さを取得する。
    float GetVertexHeight(const TerrainLayer& layer, int gridX, int gridZ)
    {
        if (gridX < 0 || gridZ < 0 || gridX >= layer.gridWidth || gridZ >= layer.gridHeight)
        {
            return 0.0f;
        }

        // インデックスを用意する。
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = gridZ * layer.gridWidth + gridX;

        if (index < 0 || index >= static_cast<int>(layer.heights.size()))
        {
            return 0.0f;
        }

        return layer.heights[index];
    }

    // 頂点 高さを設定する。
    void SetVertexHeight(TerrainLayer& layer, int gridX, int gridZ, float height)
    {
        EnsureLayerHeights(layer);

        if (gridX < 0 || gridZ < 0 || gridX >= layer.gridWidth || gridZ >= layer.gridHeight)
        {
            return;
        }

        layer.heights[gridZ * layer.gridWidth + gridX] = height;
    }

    // 頂点 Enabledに該当するか判定する。
    bool IsVertexEnabled(const TerrainLayer& layer, int gridX, int gridZ)
    {
        if (gridX < 0 || gridZ < 0 || gridX >= layer.gridWidth || gridZ >= layer.gridHeight)
        {
            return false;
        }

        // 条件 (layer.vertexEnabled.empty()) を確認する。
        if (layer.vertexEnabled.empty())
        {
            return true;
        }

        // インデックスを用意する。
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = gridZ * layer.gridWidth + gridX;

        if (index < 0 || index >= static_cast<int>(layer.vertexEnabled.size()))
        {
            return false;
        }

        // layer.vertexEnabled[index] != 0uを返す。
        return layer.vertexEnabled[index] != 0u;
    }

    // 頂点 Enabledを設定する。
    void SetVertexEnabled(TerrainLayer& layer, int gridX, int gridZ, bool enabled)
    {
        EnsureLayerVertexEnabled(layer);

        if (gridX < 0 || gridZ < 0 || gridX >= layer.gridWidth || gridZ >= layer.gridHeight)
        {
            return;
        }

        // layer.vertexEnabled[gridZ * layer.gridWidth + gridX]を更新する。
        layer.vertexEnabled[gridZ * layer.gridWidth + gridX] = enabled ? 1u : 0u;
    }

    // セル Attribute フラグを取得する。
    std::uint32_t GetCellAttributeFlags(const TerrainLayer& layer, int cellX, int cellZ)
    {
        if (!IsCellIndexValid(layer, cellX, cellZ))
        {
            return CellAttributeNone;
        }

        // インデックスを用意する。
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = cellZ * (layer.gridWidth - 1) + cellX;

        if (index < 0 || index >= static_cast<int>(layer.cellAttributeFlags.size()))
        {
            return CellAttributeNone;
        }

        return layer.cellAttributeFlags[index];
    }

    // セル Attribute フラグを設定する。
    void SetCellAttributeFlags(TerrainLayer& layer, int cellX, int cellZ, std::uint32_t flags)
    {
        EnsureLayerCellAttributes(layer);

        if (!IsCellIndexValid(layer, cellX, cellZ))
        {
            return;
        }

        // インデックスを用意する。
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = cellZ * (layer.gridWidth - 1) + cellX;
        layer.cellAttributeFlags[index] = flags;
    }

    // セル Ground テクスチャ IDを取得する。
    int GetCellGroundTextureId(const TerrainLayer& layer, int cellX, int cellZ)
    {
        if (!IsCellIndexValid(layer, cellX, cellZ))
        {
            return layer.groundTextureId;
        }

        // インデックスを用意する。
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = cellZ * (layer.gridWidth - 1) + cellX;

        if (index < 0 || index >= static_cast<int>(layer.cellGroundTextureIds.size()))
        {
            return layer.groundTextureId;
        }

        return layer.cellGroundTextureIds[index];
    }

    // セル Ground テクスチャ IDを設定する。
    void SetCellGroundTextureId(TerrainLayer& layer, int cellX, int cellZ, int textureId)
    {
        EnsureLayerCellGroundTextures(layer);

        if (!IsCellIndexValid(layer, cellX, cellZ))
        {
            return;
        }

        // インデックスを用意する。
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = cellZ * (layer.gridWidth - 1) + cellX;
        layer.cellGroundTextureIds[index] = textureId;
    }

    // セル Attribute Flagが存在するか判定する。
    bool HasCellAttributeFlag(const TerrainLayer& layer, int cellX, int cellZ, std::uint32_t flag)
    {
        return (GetCellAttributeFlags(layer, cellX, cellZ) & flag) != 0u;
    }

    // Maximum_Slope_Degreesを算出する。
    float CalculateMaximumSlopeDegrees(float h00, float h10, float h01, float h11, float cellSize)
    {
        if (cellSize <= 0.0f)
        {
            return 90.0f;
        }

        // first 三角形 Riseを用意する。
        // firstTriangleRise は sqrt から取得した 先頭 Triangle Rise。後続の計算や参照に使う。
        const float firstTriangleRise = std::sqrt(
            (h10 - h00) * (h10 - h00) +
            (h01 - h00) * (h01 - h00));
        // secondTriangleRise は sqrt から取得した secondTriangleRise。後続の計算や参照に使う。
        const float secondTriangleRise = std::sqrt(
            (h11 - h01) * (h11 - h01) +
            (h11 - h10) * (h11 - h10));
        // maximumRise は 最大 Riseを保持し、処理結果として呼び出し元へ返す。
        const float maximumRise = std::max(firstTriangleRise, secondTriangleRise);
        // kRadiansToDegrees は kRadiansToDegreesの固定値。対応する処理の既定値や計算の基準にする。
        constexpr float kRadiansToDegrees = 57.29577951308232f;
        return std::atan(maximumRise / cellSize) * kRadiansToDegrees;
    }

    // セル Maximum Slope Degreesを取得する。
    float GetCellMaximumSlopeDegrees(const TerrainLayer& layer, int cellX, int cellZ)
    {
        if (!IsCellIndexValid(layer, cellX, cellZ))
        {
            return 90.0f;
        }

        // CalculateMaximumSlopeDegrees( GetVertexHeight(layer, cellX, cellZ), GetVertexHeigh などを返す。
        return CalculateMaximumSlopeDegrees(
            GetVertexHeight(layer, cellX, cellZ),
            GetVertexHeight(layer, cellX + 1, cellZ),
            GetVertexHeight(layer, cellX, cellZ + 1),
            GetVertexHeight(layer, cellX + 1, cellZ + 1),
            layer.cellSize);
    }

    // セル Walkableに該当するか判定する。
    bool IsCellWalkable(const TerrainLayer& layer, int cellX, int cellZ)
    {
        if (!IsCellIndexValid(layer, cellX, cellZ))
        {
            return false;
        }

        // 条件 (!IsVertexEnabled(layer, cellX, cellZ) || !IsVertexEnabled(layer, cellX + 1, cellZ など を確認する。
        if (!IsVertexEnabled(layer, cellX, cellZ) ||
            !IsVertexEnabled(layer, cellX + 1, cellZ) ||
            !IsVertexEnabled(layer, cellX, cellZ + 1) ||
            !IsVertexEnabled(layer, cellX + 1, cellZ + 1))
        {
            return false;
        }

        // フラグを用意する。
        // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
        const std::uint32_t flags = GetCellAttributeFlags(layer, cellX, cellZ);

        if ((flags & (CellAttributeBlocked | CellAttributeRemoved | CellAttributeWaterLake |
            CellAttributeHole)) != 0u)
        {
            return false;
        }

        // GetCellMaximumSlopeDegrees(layer, cellX, cellZ) <= MaximumWalkableSlopeDegreesを返す。
        return GetCellMaximumSlopeDegrees(layer, cellX, cellZ) <= MaximumWalkableSlopeDegrees;
    }

    // レイヤー インデックス By IDを検索する。
    int FindLayerIndexById(const MapData& mapData, int layerId)
    {
        // iがstatic_cast<int>(mapData.terrainLayers.size())未満の範囲を順に処理する。
        for (int i = 0; i < static_cast<int>(mapData.terrainLayers.size()); ++i)
        {
            if (mapData.terrainLayers[i].id == layerId)
            {
                return i;
            }
        }

        return -1;
    }

    // Get セル From 位置の条件を満たす場合に処理する。
    bool TryGetCellFromPosition(const TerrainLayer& layer, const Vec2& position, int& outCellX, int& outCellZ)
    {
        // cellWidth は セル 幅を保持し、条件を満たすか判定するために使う。
        const int cellWidth = std::max(0, layer.gridWidth - 1);
        // cellHeight は セル 高さを保持し、条件を満たすか判定するために使う。
        const int cellHeight = std::max(0, layer.gridHeight - 1);

        if (cellWidth <= 0 || cellHeight <= 0 || layer.cellSize <= 0.0f)
        {
            return false;
        }

        // 最小 Xを用意する。
        // minX は 最小 X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float minX = layer.center.x - (static_cast<float>(cellWidth) * layer.cellSize * 0.5f);
        // minZ は 最小 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float minZ = layer.center.z - (static_cast<float>(cellHeight) * layer.cellSize * 0.5f);
        // localX は local X座標を保持し、条件を満たすか判定するために使う。
        const float localX = position.x - minX;
        // localZ は local Z座標を保持し、条件を満たすか判定するために使う。
        const float localZ = position.z - minZ;

        if (localX < 0.0f || localZ < 0.0f)
        {
            return false;
        }

        // セル Xを用意する。
        // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
        const int cellX = static_cast<int>(localX / layer.cellSize);
        // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
        const int cellZ = static_cast<int>(localZ / layer.cellSize);

        if (!IsCellIndexValid(layer, cellX, cellZ))
        {
            return false;
        }

        // out セル Xを更新する。
        outCellX = cellX;
        outCellZ = cellZ;
        return true;
    }

    // Get レイヤー And セルの条件を満たす場合に処理する。
    bool TryGetLayerAndCell(const MapData& mapData, const LayerPoint& point, int& outLayerIndex, int& outCellX, int& outCellZ)
    {
        outLayerIndex = FindLayerIndexById(mapData, point.layerId);

        if (outLayerIndex < 0)
        {
            return false;
        }

        return TryGetCellFromPosition(mapData.terrainLayers[outLayerIndex], point.xz, outCellX, outCellZ);
    }

    // Get レイヤー And セルの条件を満たす場合に処理する。
    bool TryGetLayerAndCell(const MapData& mapData, int layerId, const Vec2& position, int& outLayerIndex, int& outCellX, int& outCellZ)
    {
        outLayerIndex = FindLayerIndexById(mapData, layerId);

        if (outLayerIndex < 0)
        {
            return false;
        }

        return TryGetCellFromPosition(mapData.terrainLayers[outLayerIndex], position, outCellX, outCellZ);
    }

    // Blocked セルに該当するか判定する。
    bool IsBlockedCell(const TerrainLayer& layer, int cellX, int cellZ)
    {
        // flags は GetCellAttributeFlags から取得した フラグ。処理結果として呼び出し元に返す。
        const std::uint32_t flags = GetCellAttributeFlags(layer, cellX, cellZ);
        return (flags & (CellAttributeBlocked | CellAttributeRemoved)) != 0u;
    }

    // Hazard セルに該当するか判定する。
    bool IsHazardCell(const TerrainLayer& layer, int cellX, int cellZ)
    {
        return HasCellAttributeFlag(layer, cellX, cellZ, CellAttributeHazard);
    }

    // ロープ アンカー セルに該当するか判定する。
    bool IsRopeAnchorCell(const TerrainLayer& layer, int cellX, int cellZ)
    {
        return HasCellAttributeFlag(layer, cellX, cellZ, CellAttributeRopeAnchor);
    }

    struct ReachableCellKey
    {
        /// layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        int layerIndex = -1;
        /// cellX は セル X座標を保持し、処理結果として呼び出し元へ返す。
        int cellX = -1;
        /// cellZ は セル Z座標を保持し、処理結果として呼び出し元へ返す。
        int cellZ = -1;

        // operator< の条件を判定して結果を返す。
        bool operator<(const ReachableCellKey& other) const
        {
            if (layerIndex != other.layerIndex) return layerIndex < other.layerIndex;
            if (cellX != other.cellX) return cellX < other.cellX;
            return cellZ < other.cellZ;
        }
    };

    // Reachable セル Setを組み立てる。
    std::set<ReachableCellKey> BuildReachableCellSet(const MapData& mapData)
    {
        // visited は visitedを保持し、処理結果として呼び出し元へ返す。
        std::set<ReachableCellKey> visited;
        // startLayerIndex は 開始 レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        int startLayerIndex = -1;
        // startCellX は 開始 セル X座標を保持し、条件を満たすか判定するために使う。
        int startCellX = -1;
        // startCellZ は 開始 セル Z座標を保持し、条件を満たすか判定するために使う。
        int startCellZ = -1;

        if (!TryGetLayerAndCell(mapData, mapData.playerStartPoint, startLayerIndex, startCellX, startCellZ))
        {
            return visited;
        }

        // & startLayerを用意する。
        const TerrainLayer& startLayer = mapData.terrainLayers[startLayerIndex];

        if (IsBlockedCell(startLayer, startCellX, startCellZ))
        {
            return visited;
        }

        // ロープ Linksを用意する。
        // ropeLinks は ロープ Linksを保持し、条件を満たすか判定するために使う。
        std::map<ReachableCellKey, std::vector<ReachableCellKey>> ropeLinks;

        // mapData.ropesの要素数分を順に処理する。各回で push_backを処理する。
        for (const RopePoint& rope : mapData.ropes)
        {
            // topLayerIndex は top レイヤー インデックスを保持し、一覧から対象を特定するために使う。
            int topLayerIndex = -1;
            // topCellX は top セル X座標を保持し、条件を満たすか判定するために使う。
            int topCellX = -1;
            // topCellZ は top セル Z座標を保持し、条件を満たすか判定するために使う。
            int topCellZ = -1;
            // bottomLayerIndex は bottom レイヤー インデックスを保持し、一覧から対象を特定するために使う。
            int bottomLayerIndex = -1;
            // bottomCellX は bottom セル X座標を保持し、条件を満たすか判定するために使う。
            int bottomCellX = -1;
            // bottomCellZ は bottom セル Z座標を保持し、条件を満たすか判定するために使う。
            int bottomCellZ = -1;

            if (!TryGetLayerAndCell(mapData, rope.topLayerId, rope.topXZ, topLayerIndex, topCellX, topCellZ))
            {
                continue;
            }

            if (!TryGetLayerAndCell(mapData, rope.bottomLayerId, rope.bottomXZ, bottomLayerIndex, bottomCellX, bottomCellZ))
            {
                continue;
            }

            // top キーを用意する。
            // topKey は top キーを保持し、配列や一覧の参照位置を指定する。
            ReachableCellKey topKey{ topLayerIndex, topCellX, topCellZ };
            // bottomKey は bottom キーを保持し、配列や一覧の参照位置を指定する。
            ReachableCellKey bottomKey{ bottomLayerIndex, bottomCellX, bottomCellZ };
            ropeLinks[topKey].push_back(bottomKey);
            ropeLinks[bottomKey].push_back(topKey);
        }

        // mapData.floorWalkConnectionsの要素数分を順に処理する。各回で push_backを処理する。
        for (const FloorWalkConnection& connection : mapData.floorWalkConnections)
        {
            // fromLayerIndex は from レイヤー インデックスを保持し、一覧から対象を特定するために使う。
            int fromLayerIndex = -1;
            // fromCellX は from セル X座標を保持し、条件を満たすか判定するために使う。
            int fromCellX = -1;
            // fromCellZ は from セル Z座標を保持し、条件を満たすか判定するために使う。
            int fromCellZ = -1;
            // toLayerIndex は to レイヤー インデックスを保持し、一覧から対象を特定するために使う。
            int toLayerIndex = -1;
            // toCellX は to セル X座標を保持し、条件を満たすか判定するために使う。
            int toCellX = -1;
            // toCellZ は to セル Z座標を保持し、条件を満たすか判定するために使う。
            int toCellZ = -1;

            if (!TryGetLayerAndCell(mapData, connection.fromLayerId, connection.fromXZ,
                fromLayerIndex, fromCellX, fromCellZ) ||
                !TryGetLayerAndCell(mapData, connection.toLayerId, connection.toXZ,
                    toLayerIndex, toCellX, toCellZ))
                continue;
            // fromKey は from キーを保持し、配列や一覧の参照位置を指定する。
            ReachableCellKey fromKey{ fromLayerIndex, fromCellX, fromCellZ };
            // toKey は to キーを保持し、配列や一覧の参照位置を指定する。
            ReachableCellKey toKey{ toLayerIndex, toCellX, toCellZ };
            ropeLinks[fromKey].push_back(toKey);
            ropeLinks[toKey].push_back(fromKey);
        }

        // pendingを用意する。
        // pending は pendingを保持し、条件を満たすか判定するために使う。
        std::queue<ReachableCellKey> pending;
        // startKey は 開始 キーを保持し、insert に渡すときに使う。
        ReachableCellKey startKey{ startLayerIndex, startCellX, startCellZ };
        visited.insert(startKey);
        pending.push(startKey);

        // offsets[4][2]を用意する。
        const int offsets[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

        // 条件 (!pending.empty()) を満たす間繰り返す。各回で popを処理する。pushを処理する。
        while (!pending.empty())
        {
            // current は 現在を保持し、配列や一覧の参照位置を指定する。
            const ReachableCellKey current = pending.front();
            pending.pop();

            // & currentLayerを用意する。
            const TerrainLayer& currentLayer = mapData.terrainLayers[current.layerIndex];

            // offsetIndexが4未満の範囲を順に処理する。各回で pushを処理する。
            for (int offsetIndex = 0; offsetIndex < 4; ++offsetIndex)
            {
                // nextCellX は 次 セル X座標を保持し、条件を満たすか判定するために使う。
                const int nextCellX = current.cellX + offsets[offsetIndex][0];
                // nextCellZ は 次 セル Z座標を保持し、条件を満たすか判定するために使う。
                const int nextCellZ = current.cellZ + offsets[offsetIndex][1];

                if (!IsCellIndexValid(currentLayer, nextCellX, nextCellZ))
                {
                    continue;
                }

                if (IsBlockedCell(currentLayer, nextCellX, nextCellZ))
                {
                    continue;
                }

                // next キーを用意する。
                // nextKey は 次 キーを保持し、条件を満たすか判定するために使う。
                ReachableCellKey nextKey{ current.layerIndex, nextCellX, nextCellZ };

                if (visited.insert(nextKey).second)
                {
                    pending.push(nextKey);
                }
            }

            // ロープ Itを用意する。
            // ropeIt は find から取得した ロープ It。後続処理を続けられるか判定するために使う。
            const auto ropeIt = ropeLinks.find(current);

            if (ropeIt == ropeLinks.end())
            {
                continue;
            }

            // ropeIt->secondの要素数分を順に処理する。各回で pushを処理する。
            for (const ReachableCellKey& linkedCell : ropeIt->second)
            {
                const TerrainLayer& linkedLayer = mapData.terrainLayers[linkedCell.layerIndex];

                if (IsBlockedCell(linkedLayer, linkedCell.cellX, linkedCell.cellZ))
                {
                    continue;
                }

                // 条件 (visited.insert(linkedCell).second) を確認する。
                if (visited.insert(linkedCell).second)
                {
                    pending.push(linkedCell);
                }
            }
        }

        // visitedを返す。
        return visited;
    }

    // マップ データの整合性を検証する。
    std::vector<ValidationIssue> ValidateMapData(const MapData& mapData)
    {
        // issues は issuesを保持し、処理結果として呼び出し元へ返す。
        std::vector<ValidationIssue> issues;

        if (mapData.terrainLayers.empty())
        {
            issues.push_back({ ValidationIssue::Error, u8"地形レイヤーが 1 枚もありません。" });
            return issues;
        }

        // has 可視 レイヤーを用意する。
        // hasVisibleLayer は has 表示 レイヤーのフラグ。条件分岐の切り替えに使う。
        bool hasVisibleLayer = false;

        // iがstatic_cast<int>(mapData.terrainLayers.size())未満の範囲を順に処理する。各回で has 可視 レイヤーを更新する。push_backを処理する。
        for (int i = 0; i < static_cast<int>(mapData.terrainLayers.size()); ++i)
        {
            const TerrainLayer& layer = mapData.terrainLayers[i];
            hasVisibleLayer |= layer.visible;

            if (layer.gridWidth < 2 || layer.gridHeight < 2)
            {
                issues.push_back({ ValidationIssue::Error, u8"グリッドサイズが 2 未満のレイヤーがあります。" });
            }

            if (layer.cellSize <= 0.0f)
            {
                issues.push_back({ ValidationIssue::Error, u8"セルサイズが 0 以下のレイヤーがあります。" });
            }

            if (static_cast<int>(layer.heights.size()) != GetLayerVertexCount(layer))
            {
                issues.push_back({ ValidationIssue::Warning, u8"頂点高さ配列サイズがグリッドと一致していません。保存時に補正されます。" });
            }

            if (!layer.vertexEnabled.empty() && static_cast<int>(layer.vertexEnabled.size()) != GetLayerVertexCount(layer))
            {
                issues.push_back({ ValidationIssue::Warning, u8"頂点有効配列サイズがグリッドと一致していません。保存時に補正されます。" });
            }

            if (static_cast<int>(layer.cellAttributeFlags.size()) != GetLayerCellCount(layer))
            {
                issues.push_back({ ValidationIssue::Warning, u8"セル属性配列サイズがグリッドと一致していません。保存時に補正されます。" });
            }

            if (!layer.cellGroundTextureIds.empty() && static_cast<int>(layer.cellGroundTextureIds.size()) != GetLayerCellCount(layer))
            {
                issues.push_back({ ValidationIssue::Warning, u8"セル別地面テクスチャ配列サイズがグリッドと一致していません。保存時に補正されます。" });
            }

            // jがstatic_cast<int>(mapData.terrainLayers.size())未満の範囲を順に処理する。各回で push_backを処理する。
            for (int j = i + 1; j < static_cast<int>(mapData.terrainLayers.size()); ++j)
            {
                if (mapData.terrainLayers[j].id == layer.id)
                {
                    issues.push_back({ ValidationIssue::Error, u8"重複したレイヤー ID があります。" });
                }
            }
        }

        // 条件 (!hasVisibleLayer) を確認する。
        if (!hasVisibleLayer)
        {
            issues.push_back({ ValidationIssue::Warning, u8"可視状態のレイヤーが 1 枚もありません。" });
        }

        // 開始 レイヤー インデックスを用意する。
        // startLayerIndex は 開始 レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        int startLayerIndex = -1;
        // startCellX は 開始 セル X座標を保持し、条件を満たすか判定するために使う。
        int startCellX = -1;
        // startCellZ は 開始 セル Z座標を保持し、条件を満たすか判定するために使う。
        int startCellZ = -1;

        if (!TryGetLayerAndCell(mapData, mapData.playerStartPoint, startLayerIndex, startCellX, startCellZ))
        {
            issues.push_back({ ValidationIssue::Error, u8"プレイヤー開始地点が有効なセル範囲外にあります。" });
        }
        else
        {
            const TerrainLayer& startLayer = mapData.terrainLayers[startLayerIndex];

            if (IsBlockedCell(startLayer, startCellX, startCellZ))
            {
                issues.push_back({ ValidationIssue::Error, u8"プレイヤー開始地点が歩行不可セル上にあります。" });
            }

            if (IsHazardCell(startLayer, startCellX, startCellZ))
            {
                issues.push_back({ ValidationIssue::Warning, u8"プレイヤー開始地点が危険地形セル上にあります。" });
            }
        }

        // 帰還 レイヤー インデックスを用意する。
        // returnLayerIndex は return レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        int returnLayerIndex = -1;
        // returnCellX は return セル X座標を保持し、条件を満たすか判定するために使う。
        int returnCellX = -1;
        // returnCellZ は return セル Z座標を保持し、条件を満たすか判定するために使う。
        int returnCellZ = -1;

        if (!TryGetLayerAndCell(mapData, mapData.returnPoint, returnLayerIndex, returnCellX, returnCellZ))
        {
            issues.push_back({ ValidationIssue::Error, u8"帰還地点が有効なセル範囲外にあります。" });
        }
        else
        {
            const TerrainLayer& returnLayer = mapData.terrainLayers[returnLayerIndex];

            if (IsBlockedCell(returnLayer, returnCellX, returnCellZ))
            {
                issues.push_back({ ValidationIssue::Error, u8"帰還地点が歩行不可セル上にあります。" });
            }

            if (IsHazardCell(returnLayer, returnCellX, returnCellZ))
            {
                issues.push_back({ ValidationIssue::Warning, u8"帰還地点が危険地形セル上にあります。" });
            }
        }

        // has Enabled 採掘 地点を用意する。
        // hasEnabledMiningPoint は has 有効 Mining 地点のフラグ。条件分岐の切り替えに使う。
        bool hasEnabledMiningPoint = false;

        // mapData.ropesの要素数分を順に処理する。各回で push_backを処理する。
        for (const RopePoint& rope : mapData.ropes)
        {
            // topLayerIndex は top レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            int topLayerIndex = -1;
            // topCellX は top セル X座標を保持し、条件を満たすか判定するために使う。
            int topCellX = -1;
            // topCellZ は top セル Z座標を保持し、条件を満たすか判定するために使う。
            int topCellZ = -1;
            // bottomLayerIndex は bottom レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            int bottomLayerIndex = -1;
            // bottomCellX は bottom セル X座標を保持し、条件を満たすか判定するために使う。
            int bottomCellX = -1;
            // bottomCellZ は bottom セル Z座標を保持し、条件を満たすか判定するために使う。
            int bottomCellZ = -1;

            if (!TryGetLayerAndCell(mapData, rope.topLayerId, rope.topXZ, topLayerIndex, topCellX, topCellZ) ||
                !TryGetLayerAndCell(mapData, rope.bottomLayerId, rope.bottomXZ, bottomLayerIndex, bottomCellX, bottomCellZ))
            {
                issues.push_back({ ValidationIssue::Error, u8"ロープの接続位置がレイヤー範囲外です。" });
                continue;
            }

            // & topLayerを用意する。
            const TerrainLayer& topLayer = mapData.terrainLayers[topLayerIndex];
            const TerrainLayer& bottomLayer = mapData.terrainLayers[bottomLayerIndex];

            if (rope.topLayerId != rope.bottomLayerId && topLayer.layerDepth >= bottomLayer.layerDepth)
            {
                issues.push_back({ ValidationIssue::Warning, u8"ロープの上層 / 下層深度関係が不自然です。" });
            }

            if (IsBlockedCell(topLayer, topCellX, topCellZ) || IsBlockedCell(bottomLayer, bottomCellX, bottomCellZ))
            {
                issues.push_back({ ValidationIssue::Error, u8"ロープ接続先に歩行不可セルがあります。" });
            }

            if (!IsRopeAnchorCell(topLayer, topCellX, topCellZ) || !IsRopeAnchorCell(bottomLayer, bottomCellX, bottomCellZ))
            {
                issues.push_back({ ValidationIssue::Warning, u8"ロープ接続先にロープアンカー属性が付いていません。" });
            }
        }

        // mapData.layerGatesの要素数分を順に処理する。各回で push_backを処理する。
        for (const LayerGatePoint& gate : mapData.layerGates)
        {
            // ropeLayerIndex は ロープ レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            int ropeLayerIndex = -1;
            // ropeCellX は ロープ セル X座標を保持し、条件を満たすか判定するために使う。
            int ropeCellX = -1;
            // ropeCellZ は ロープ セル Z座標を保持し、条件を満たすか判定するために使う。
            int ropeCellZ = -1;

            if (!TryGetLayerAndCell(mapData, gate.layerId, gate.ropeXZ, ropeLayerIndex, ropeCellX, ropeCellZ))
            {
                issues.push_back({ ValidationIssue::Error, u8"層間口のロープ端点がレイヤー範囲外です。" });
                continue;
            }

            const TerrainLayer& layer = mapData.terrainLayers[ropeLayerIndex];

            if (IsBlockedCell(layer, ropeCellX, ropeCellZ))
            {
                issues.push_back({ ValidationIssue::Error, u8"層間口のロープ端点が歩行不可セル上にあります。" });
            }

            // 条件 (!gate.isEntry) を確認する。
            if (!gate.isEntry)
            {
                // loadLayerIndex は load レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
                int loadLayerIndex = -1;
                // loadCellX は load セル X座標を保持し、条件を満たすか判定するために使う。
                int loadCellX = -1;
                // loadCellZ は load セル Z座標を保持し、条件を満たすか判定するために使う。
                int loadCellZ = -1;

                if (!TryGetLayerAndCell(mapData, gate.layerId, gate.loadXZ, loadLayerIndex, loadCellX, loadCellZ))
                {
                    issues.push_back({ ValidationIssue::Error, u8"層出口のロード地点がレイヤー範囲外です。" });
                    continue;
                }

                if (IsBlockedCell(mapData.terrainLayers[loadLayerIndex], loadCellX, loadCellZ))
                {
                    issues.push_back({ ValidationIssue::Error, u8"層出口のロード地点が歩行不可セル上にあります。" });
                }
            }
        }

        // mapData.environmentObjectsの要素数分を順に処理する。各回で push_backを処理する。
        for (const EnvironmentObject& object : mapData.environmentObjects)
        {
            // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            int layerIndex = -1;
            // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
            int cellX = -1;
            // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
            int cellZ = -1;

            if (object.modelId.empty())
            {
                issues.push_back({ ValidationIssue::Error, u8"環境オブジェクトのモデルIDが空です。" });
            }

            if (object.scaleX <= 0.0f || object.scaleY <= 0.0f || object.scaleZ <= 0.0f)
            {
                issues.push_back({ ValidationIssue::Error, u8"環境オブジェクトのサイズが0以下です。" });
            }

            if (!std::isfinite(object.worldY))
                issues.push_back({ ValidationIssue::Error, u8"環境オブジェクトの固定Yが不正です。" });
            if ((object.followTerrain && !TryGetLayerAndCell(mapData, object.layerId, object.xz, layerIndex, cellX, cellZ)) ||
                (!object.followTerrain && FindLayerIndexById(mapData, object.layerId) < 0))
            {
                issues.push_back({ ValidationIssue::Error, u8"環境オブジェクトが有効なセル範囲外にあります。" });
            }
        }

        // ボックス Idsを用意する。
        // boxIds は boxIdsを保持し、条件を満たすか判定するために使う。
        std::set<std::string> boxIds;

        // mapData.collisionBoxesの要素数分を順に処理する。各回で push_backを処理する。
        for (const CollisionBox& box : mapData.collisionBoxes)
        {
            if (box.id.empty() || !boxIds.insert(box.id).second)
                issues.push_back({ ValidationIssue::Error, u8"ボックスIDが空または重複しています。" });
            if (!std::isfinite(box.centerX) || !std::isfinite(box.centerY) || !std::isfinite(box.centerZ) ||
                !std::isfinite(box.rotationYDegrees) ||
                !std::isfinite(box.sizeX) || !std::isfinite(box.sizeY) || !std::isfinite(box.sizeZ) ||
                box.sizeX <= 0.0f || box.sizeY <= 0.0f || box.sizeZ <= 0.0f)
                issues.push_back({ ValidationIssue::Error, u8"ボックスの位置・回転・寸法が不正です。" });
            if (box.role < CollisionBoxRole::Solid || box.role > CollisionBoxRole::Ceiling)
                issues.push_back({ ValidationIssue::Error, u8"ボックスの用途が不正です。" });
        }

        // mapData.basesの要素数分を順に処理する。各回で push_backを処理する。
        for (std::size_t i = 0; i < mapData.bases.size(); ++i)
        {
            const BasePoint& base = mapData.bases[i];
            // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            int layerIndex = -1;
            // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
            int cellX = -1;
            // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
            int cellZ = -1;

            if (!TryGetLayerAndCell(mapData, base.layerId, base.xz, layerIndex, cellX, cellZ))
                issues.push_back({ ValidationIssue::Error, u8"拠点中心が有効なセル範囲外にあります。" });
            if (base.footprintCells != 2 && base.footprintCells != 3)
                issues.push_back({ ValidationIssue::Error, u8"拠点の占有セル数が不正です。" });
            // mapData.basesの要素数分を順に処理する。各回で push_backを処理する。
            for (std::size_t j = i + 1; j < mapData.bases.size(); ++j)
                if (mapData.bases[j].type == base.type)
                    issues.push_back({ ValidationIssue::Error, u8"同じ種類の拠点が複数あります。" });
        }

        // mapData.miningPointsの要素数分を順に処理する。各回で push_backを処理する。has Enabled 採掘 地点を更新する。
        for (const MiningPoint& point : mapData.miningPoints)
        {
            // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            int layerIndex = -1;
            // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
            int cellX = -1;
            // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
            int cellZ = -1;

            if (!TryGetLayerAndCell(mapData, point.layerId, point.xz, layerIndex, cellX, cellZ))
            {
                issues.push_back({ ValidationIssue::Error, u8"採掘ポイントが有効なセル範囲外にあります。" });
                continue;
            }

            // has Enabled 採掘 地点を更新する。
            hasEnabledMiningPoint |= point.enabled;
            const TerrainLayer& layer = mapData.terrainLayers[layerIndex];

            if (IsBlockedCell(layer, cellX, cellZ))
            {
                issues.push_back({ ValidationIssue::Error, u8"採掘ポイントが歩行不可セル上にあります。" });
            }

            if (IsHazardCell(layer, cellX, cellZ))
            {
                issues.push_back({ ValidationIssue::Warning, u8"採掘ポイントが危険地形セル上にあります。" });
            }
        }

        // 条件 (!hasEnabledMiningPoint) を確認する。
        if (!hasEnabledMiningPoint)
        {
            issues.push_back({ ValidationIssue::Warning, u8"有効な採掘ポイントが 1 つもありません。" });
        }

        // reachableCellsを用意する。
        // reachableCells は BuildReachableCellSet から取得した reachableCells。後続処理を続けられるか判定するために使う。
        const std::set<ReachableCellKey> reachableCells = BuildReachableCellSet(mapData);

        if (reachableCells.empty())
        {
            issues.push_back({ ValidationIssue::Error, u8"プレイヤー開始地点から移動可能なセルを構築できません。" });
            return issues;
        }

        // 条件 (returnLayerIndex >= 0) を確認する。
        if (returnLayerIndex >= 0)
        {
            // returnKey は return キーを保持し、条件を満たすか判定するために使う。
            const ReachableCellKey returnKey{ returnLayerIndex, returnCellX, returnCellZ };

            if (reachableCells.find(returnKey) == reachableCells.end())
            {
                issues.push_back({ ValidationIssue::Error, u8"プレイヤー開始地点から帰還地点へ到達できません。" });
            }
        }

        // reachable 採掘 地点 件数を用意する。
        // reachableMiningPointCount は reachable Mining 地点 件数を保持し、条件を満たすか判定するために使う。
        int reachableMiningPointCount = 0;

        // mapData.miningPointsの要素数分を順に処理する。
        for (const MiningPoint& point : mapData.miningPoints)
        {
            if (!point.enabled)
            {
                continue;
            }

            // レイヤー インデックスを用意する。
            // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            int layerIndex = -1;
            // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
            int cellX = -1;
            // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
            int cellZ = -1;

            if (!TryGetLayerAndCell(mapData, point.layerId, point.xz, layerIndex, cellX, cellZ))
            {
                continue;
            }

            // 採掘 キーを用意する。
            // miningKey は mining キーを保持し、条件を満たすか判定するために使う。
            const ReachableCellKey miningKey{ layerIndex, cellX, cellZ };

            if (reachableCells.find(miningKey) != reachableCells.end())
            {
                ++reachableMiningPointCount;
            }
        }

        // 条件 (hasEnabledMiningPoint && reachableMiningPointCount == 0) を確認する。
        if (hasEnabledMiningPoint && reachableMiningPointCount == 0)
        {
            issues.push_back({ ValidationIssue::Warning, u8"プレイヤー開始地点から到達可能な有効採掘ポイントがありません。" });
        }

        // issuesを返す。
        return issues;
    }

    // 既定 マップを作成する。
    MapData CreateDefaultMap()
    {
        // mapData は マップ データを保持し、処理結果として呼び出し元へ返す。
        MapData mapData;

        // upper レイヤーを用意する。
        // upperLayer は upper レイヤーを保持し、EnsureLayerHeights に渡すときに使う。
        TerrainLayer upperLayer;
        upperLayer.id = 0;
        upperLayer.center = { 0.0f, 0.0f };
        upperLayer.layerDepth = 0.0f;
        upperLayer.gridWidth = 64;
        upperLayer.gridHeight = 64;
        upperLayer.cellSize = 1.0f;
        upperLayer.groundTextureId = 0;
        upperLayer.visible = true;
        upperLayer.locked = false;
        EnsureLayerHeights(upperLayer);
        EnsureLayerCellAttributes(upperLayer);

        // lower レイヤーを用意する。
        // lowerLayer は lower レイヤーを保持し、EnsureLayerHeights に渡すときに使う。
        TerrainLayer lowerLayer;
        lowerLayer.id = 1;
        lowerLayer.center = { 10.0f, 8.0f };
        lowerLayer.layerDepth = 4.0f;
        lowerLayer.gridWidth = 48;
        lowerLayer.gridHeight = 48;
        lowerLayer.cellSize = 1.0f;
        lowerLayer.groundTextureId = 2;
        lowerLayer.visible = true;
        lowerLayer.locked = false;
        EnsureLayerHeights(lowerLayer);
        EnsureLayerCellAttributes(lowerLayer);

        // xがupperLayer.gridWidth - 1未満の範囲を順に処理する。各回で セル Attribute フラグを設定する。
        for (int x = 0; x < upperLayer.gridWidth - 1; ++x)
        {
            SetCellAttributeFlags(upperLayer, x, 0, CellAttributeCliffEdge);
            SetCellAttributeFlags(upperLayer, x, upperLayer.gridHeight - 2, CellAttributeCliffEdge);
        }

        // zがupperLayer.gridHeight - 1未満の範囲を順に処理する。各回で セル Attribute フラグを設定する。
        for (int z = 0; z < upperLayer.gridHeight - 1; ++z)
        {
            SetCellAttributeFlags(upperLayer, 0, z, CellAttributeCliffEdge);
            SetCellAttributeFlags(upperLayer, upperLayer.gridWidth - 2, z, CellAttributeCliffEdge);
        }

        // push_backを処理する。
        mapData.terrainLayers.push_back(upperLayer);
        mapData.terrainLayers.push_back(lowerLayer);

        // mapData.playerStartPointを更新する。
        mapData.playerStartPoint = { { 0.0f, 0.0f }, 0 };
        mapData.returnPoint = { { 0.0f, 0.0f }, 0 };
        mapData.autoFallStartHeight = 0.90f;

        // push_backを処理する。
        mapData.ropes.push_back({ { 7.0f, 9.0f }, { 7.0f, 9.0f }, 0, 1 });

        // miningPositions[10]を用意する。
        const Vec2 miningPositions[10] =
        {
            { -6.0f, 4.0f }, { 5.5f, 6.0f }, { 9.0f, -3.0f }, { -11.0f, -6.0f }, { 15.0f, 5.0f },
            { -18.0f, 8.0f }, { 18.0f, -11.0f }, { -4.0f, -15.0f }, { 3.0f, 18.0f }, { -16.0f, -17.0f }
        };

        // iが10未満の範囲を順に処理する。各回で point.xzを更新する。point.layerIdを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int i = 0; i < 10; ++i)
        {
            // point は 地点を作業値として保持し、処理中に更新する。
            MiningPoint point;
            point.xz = miningPositions[i];
            point.layerId = 0;
            point.visualType = i % 4;
            point.discovered = i < 3;
            point.enabled = true;
            point.respawnCandidate = i >= 5;
            point.relicName = "relic_" + std::to_string(i);
            mapData.miningPoints.push_back(point);
        }

        // マップ データを返す。
        return mapData;
    }

    // マップを保存する。
    bool SaveMap(const wchar_t* path, const MapData& mapData, std::string* errorMessage)
    {
        EnsureMapDirectories();
        // relativePath は NormalizeMapPathIntoAssets から取得した relative パス。ResolveMapPathForFileSystem に渡すときに使う。
        const std::wstring relativePath = NormalizeMapPathIntoAssets(path);
        // fileSystemPath は ResolveMapPathForFileSystem から取得した ファイル System パス。後続処理を続けられるか判定するために使う。
        const std::wstring fileSystemPath = ResolveMapPathForFileSystem(relativePath.c_str());
        EnsureDirectoryTreeForFile(fileSystemPath.c_str());

        // outを用意する。
        // out は outを保持し、条件を満たすか判定するために使う。
        std::ostringstream out;
        out << "{\n";
        AppendIndent(out, 1);
        out << "\"version\": " << kCurrentMapVersion << ",\n";
        AppendLayerPoint(out, "playerStartPoint", mapData.playerStartPoint, 1);
        out << ",\n";
        AppendLayerPoint(out, "returnPoint", mapData.returnPoint, 1);
        out << ",\n";
        AppendIndent(out, 1);
        out << "\"autoFallStartHeight\": " << mapData.autoFallStartHeight << ",\n";
        AppendIndent(out, 1);
        out << "\"pieceNames\": [";

        // mapData.pieceNamesの要素数分を順に処理する。
        for (size_t i = 0; i < mapData.pieceNames.size(); ++i)
        {
            if (i > 0) out << ", ";
            out << "\"" << mapData.pieceNames[i] << "\"";
        }

        out << "],\n";

        // Indentを末尾に追加する。
        AppendIndent(out, 1);
        out << "\"layers\": [\n";

        // iがstatic_cast<int>(mapData.terrainLayers.size())未満の範囲を順に処理する。各回で Ensure レイヤー Heightsを処理する。Ensure レイヤー 頂点 Enabledを処理する。
        for (int i = 0; i < static_cast<int>(mapData.terrainLayers.size()); ++i)
        {
            // layer は レイヤーを保持し、EnsureLayerHeights に渡すときに使う。
            TerrainLayer layer = mapData.terrainLayers[i];
            EnsureLayerHeights(layer);
            EnsureLayerVertexEnabled(layer);
            EnsureLayerCellAttributes(layer);
            EnsureLayerCellGroundTextures(layer);

            // Indentを末尾に追加する。
            AppendIndent(out, 2);
            out << "{\n";
            AppendIndent(out, 3);
            out << "\"id\": " << layer.id << ",\n";
            AppendIndent(out, 3);
            out << "\"center\": { \"x\": " << layer.center.x << ", \"z\": " << layer.center.z << " },\n";
            AppendIndent(out, 3);
            out << "\"layerDepth\": " << layer.layerDepth << ",\n";
            AppendIndent(out, 3);
            out << "\"baseWorldY\": " << layer.baseWorldY << ",\n";
            AppendIndent(out, 3);
            out << "\"gridWidth\": " << layer.gridWidth << ",\n";
            AppendIndent(out, 3);
            out << "\"gridHeight\": " << layer.gridHeight << ",\n";
            AppendIndent(out, 3);
            out << "\"cellSize\": " << layer.cellSize << ",\n";
            AppendIndent(out, 3);
            out << "\"groundTextureId\": " << layer.groundTextureId << ",\n";
            AppendIndent(out, 3);
            out << "\"visible\": " << (layer.visible ? "true" : "false") << ",\n";
            AppendIndent(out, 3);
            out << "\"locked\": " << (layer.locked ? "true" : "false") << ",\n";
            AppendIndent(out, 3);
            out << "\"previewOnly\": " << (layer.previewOnly ? "true" : "false") << ",\n";
            AppendIndent(out, 3);
            out << "\"heights\": [";

            // hがstatic_cast<int>(layer.heights.size())未満の範囲を順に処理する。
            for (int h = 0; h < static_cast<int>(layer.heights.size()); ++h)
            {
                if (h > 0) out << ", ";
                out << layer.heights[h];
            }

            out << "],\n";
            AppendIndent(out, 3);
            out << "\"vertexEnabled\": [";

            // vがstatic_cast<int>(layer.vertexEnabled.size())未満の範囲を順に処理する。
            for (int v = 0; v < static_cast<int>(layer.vertexEnabled.size()); ++v)
            {
                if (v > 0) out << ", ";
                out << static_cast<int>(layer.vertexEnabled[v]);
            }

            out << "],\n";
            AppendIndent(out, 3);
            out << "\"cellAttributeFlags\": [";

            // cがstatic_cast<int>(layer.cellAttributeFlags.size())未満の範囲を順に処理する。
            for (int c = 0; c < static_cast<int>(layer.cellAttributeFlags.size()); ++c)
            {
                if (c > 0) out << ", ";
                out << layer.cellAttributeFlags[c];
            }

            out << "],\n";
            AppendIndent(out, 3);
            out << "\"cellGroundTextureIds\": [";

            // cがstatic_cast<int>(layer.cellGroundTextureIds.size())未満の範囲を順に処理する。
            for (int c = 0; c < static_cast<int>(layer.cellGroundTextureIds.size()); ++c)
            {
                if (c > 0) out << ", ";
                out << layer.cellGroundTextureIds[c];
            }

            out << "]\n";
            AppendIndent(out, 2);
            out << "}";
            out << (i + 1 < static_cast<int>(mapData.terrainLayers.size()) ? ",\n" : "\n");
        }

        AppendIndent(out, 1);
        out << "],\n";

        // Indentを末尾に追加する。
        AppendIndent(out, 1);
        out << "\"ropes\": [\n";

        // iがstatic_cast<int>(mapData.ropes.size())未満の範囲を順に処理する。各回で Indentを末尾に追加する。
        for (int i = 0; i < static_cast<int>(mapData.ropes.size()); ++i)
        {
            const RopePoint& rope = mapData.ropes[i];
            AppendIndent(out, 2);
            out << "{ \"topX\": " << rope.topXZ.x << ", \"topZ\": " << rope.topXZ.z
                << ", \"bottomX\": " << rope.bottomXZ.x << ", \"bottomZ\": " << rope.bottomXZ.z
                << ", \"topLayerId\": " << rope.topLayerId
                << ", \"bottomLayerId\": " << rope.bottomLayerId << " }";
            out << (i + 1 < static_cast<int>(mapData.ropes.size()) ? ",\n" : "\n");
        }

        AppendIndent(out, 1);
        out << "],\n";
        AppendIndent(out, 1);
        out << "\"floorWalkConnections\": [\n";

        // iがstatic_cast<int>(mapData.floorWalkConnections.size())未満の範囲を順に処理する。各回で Indentを末尾に追加する。
        for (int i = 0; i < static_cast<int>(mapData.floorWalkConnections.size()); ++i)
        {
            const FloorWalkConnection& connection = mapData.floorWalkConnections[i];
            AppendIndent(out, 2);
            out << "{ \"fromX\": " << connection.fromXZ.x << ", \"fromZ\": " << connection.fromXZ.z
                << ", \"toX\": " << connection.toXZ.x << ", \"toZ\": " << connection.toXZ.z
                << ", \"fromLayerId\": " << connection.fromLayerId
                << ", \"toLayerId\": " << connection.toLayerId << " }";
            out << (i + 1 < static_cast<int>(mapData.floorWalkConnections.size()) ? ",\n" : "\n");
        }

        AppendIndent(out, 1);
        out << "],\n";

        // Indentを末尾に追加する。
        AppendIndent(out, 1);
        out << "\"layerGates\": [\n";

        // iがstatic_cast<int>(mapData.layerGates.size())未満の範囲を順に処理する。各回で Indentを末尾に追加する。
        for (int i = 0; i < static_cast<int>(mapData.layerGates.size()); ++i)
        {
            const LayerGatePoint& gate = mapData.layerGates[i];
            AppendIndent(out, 2);
            out << "{ \"role\": \"" << (gate.isEntry ? "entry" : "exit") << "\""
                << ", \"ropeX\": " << gate.ropeXZ.x << ", \"ropeZ\": " << gate.ropeXZ.z
                << ", \"loadX\": " << gate.loadXZ.x << ", \"loadZ\": " << gate.loadXZ.z
                << ", \"layerId\": " << gate.layerId << " }";
            out << (i + 1 < static_cast<int>(mapData.layerGates.size()) ? ",\n" : "\n");
        }

        AppendIndent(out, 1);
        out << "],\n";

        // Indentを末尾に追加する。
        AppendIndent(out, 1);
        out << "\"bases\": [\n";

        // iがstatic_cast<int>(mapData.bases.size())未満の範囲を順に処理する。各回で Indentを末尾に追加する。
        for (int i = 0; i < static_cast<int>(mapData.bases.size()); ++i)
        {
            const BasePoint& base = mapData.bases[i];
            AppendIndent(out, 2);
            out << "{ \"type\": \"" << (base.type == BaseType::SecondBase ? "second_base" : "forward_base") << "\""
                << ", \"x\": " << base.xz.x << ", \"z\": " << base.xz.z
                << ", \"layerId\": " << base.layerId
                << ", \"footprintCells\": " << base.footprintCells
                << ", \"modelOffsetX\": " << base.modelOffsetX
                << ", \"modelOffsetY\": " << base.modelOffsetY
                << ", \"modelOffsetZ\": " << base.modelOffsetZ << " }";
            out << (i + 1 < static_cast<int>(mapData.bases.size()) ? ",\n" : "\n");
        }

        AppendIndent(out, 1);
        out << "],\n";

        // Indentを末尾に追加する。
        AppendIndent(out, 1);
        out << "\"environmentObjects\": [\n";

        // iがstatic_cast<int>(mapData.environmentObjects.size())未満の範囲を順に処理する。各回で Indentを末尾に追加する。
        for (int i = 0; i < static_cast<int>(mapData.environmentObjects.size()); ++i)
        {
            const EnvironmentObject& object = mapData.environmentObjects[i];
            AppendIndent(out, 2);
            out << "{ \"modelId\": \"" << EscapeJsonString(object.modelId) << "\""
                << ", \"x\": " << object.xz.x
                << ", \"z\": " << object.xz.z
                << ", \"layerId\": " << object.layerId
                << ", \"scaleX\": " << object.scaleX
                << ", \"scaleY\": " << object.scaleY
                << ", \"scaleZ\": " << object.scaleZ
                << ", \"offsetY\": " << object.offsetY
                << ", \"followTerrain\": " << (object.followTerrain ? "true" : "false")
                << ", \"worldY\": " << object.worldY
                << ", \"rotationQuarterTurns\": " << object.rotationQuarterTurns
                << ", \"footprintAnchored\": " << (object.footprintAnchored ? "true" : "false")
                << ", \"pointLightEnabled\": " << (object.pointLightEnabled ? "true" : "false")
                << ", \"pointLightOffsetY\": " << object.pointLightOffsetY
                << ", \"pointLightColorR\": " << object.pointLightColorR
                << ", \"pointLightColorG\": " << object.pointLightColorG
                << ", \"pointLightColorB\": " << object.pointLightColorB
                << ", \"pointLightIntensity\": " << object.pointLightIntensity
                << ", \"pointLightRange\": " << object.pointLightRange << " }";
            out << (i + 1 < static_cast<int>(mapData.environmentObjects.size()) ? ",\n" : "\n");
        }

        AppendIndent(out, 1);
        out << "],\n";

        // Indentを末尾に追加する。
        AppendIndent(out, 1);
        out << "\"collisionBoxes\": [\n";

        // mapData.collisionBoxesの要素数分を順に処理する。各回で Indentを末尾に追加する。
        for (std::size_t index = 0; index < mapData.collisionBoxes.size(); ++index)
        {
            const CollisionBox& box = mapData.collisionBoxes[index];
            AppendIndent(out, 2);
            out << "{ \"id\": \"" << EscapeJsonString(box.id) << "\""
                << ", \"centerX\": " << box.centerX << ", \"centerY\": " << box.centerY
                << ", \"centerZ\": " << box.centerZ << ", \"sizeX\": " << box.sizeX
                << ", \"sizeY\": " << box.sizeY << ", \"sizeZ\": " << box.sizeZ
                << ", \"rotationYDegrees\": " << box.rotationYDegrees
                << ", \"role\": \"" << GetCollisionBoxRoleName(box.role) << "\" }";
            out << (index + 1 < mapData.collisionBoxes.size() ? ",\n" : "\n");
        }

        AppendIndent(out, 1);
        out << "],\n";
        AppendIndent(out, 1);
        out << "\"miningPoints\": [\n";

        // iがstatic_cast<int>(mapData.miningPoints.size())未満の範囲を順に処理する。各回で Indentを末尾に追加する。
        for (int i = 0; i < static_cast<int>(mapData.miningPoints.size()); ++i)
        {
            const MiningPoint& point = mapData.miningPoints[i];
            AppendIndent(out, 2);
            out << "{ \"x\": " << point.xz.x
                << ", \"z\": " << point.xz.z
                << ", \"layerId\": " << point.layerId
                << ", \"visualType\": " << point.visualType
                << ", \"discovered\": " << (point.discovered ? "true" : "false")
                << ", \"enabled\": " << (point.enabled ? "true" : "false")
                << ", \"respawnCandidate\": " << (point.respawnCandidate ? "true" : "false")
                << ", \"relicName\": \"" << EscapeJsonString(point.relicName) << "\" }";
            out << (i + 1 < static_cast<int>(mapData.miningPoints.size()) ? ",\n" : "\n");
        }

        AppendIndent(out, 1);
        out << "],\n";
        AppendIndent(out, 1);
        out << "\"fishingPoints\": [\n";

        // iがstatic_cast<int>(mapData.fishingPoints.size())未満の範囲を順に処理する。各回で Indentを末尾に追加する。
        for (int i = 0; i < static_cast<int>(mapData.fishingPoints.size()); ++i)
        {
            const FishingPoint& point = mapData.fishingPoints[i];
            AppendIndent(out, 2);
            out << "{ \"x\": " << point.xz.x << ", \"z\": " << point.xz.z
                << ", \"layerId\": " << point.layerId
                << ", \"lake\": " << (point.lake ? "true" : "false")
                << ", \"id\": \"" << EscapeJsonString(point.id) << "\" }";
            out << (i + 1 < static_cast<int>(mapData.fishingPoints.size()) ? ",\n" : "\n");
        }

        AppendIndent(out, 1);
        out << "]\n";
        out << "}\n";

        // 条件 (!WriteWholeFile(fileSystemPath.c_str(), out.str())) を確認する。
        if (!WriteWholeFile(fileSystemPath.c_str(), out.str()))
        {
            if (errorMessage) *errorMessage = "failed to open map file for writing";
            return false;
        }

        return true;
    }

    // マップを読み込む。
    bool LoadMap(const wchar_t* path, MapData& outMapData, std::string* errorMessage)
    {
        // jsonText は json テキストを保持し、条件を満たすか判定するために使う。
        std::string jsonText;
        // relativePath は NormalizeMapPathIntoAssets から取得した relative パス。ResolveMapPathForFileSystem に渡すときに使う。
        const std::wstring relativePath = NormalizeMapPathIntoAssets(path);
        // fileSystemPath は ResolveMapPathForFileSystem から取得した ファイル System パス。後続処理を続けられるか判定するために使う。
        const std::wstring fileSystemPath = ResolveMapPathForFileSystem(relativePath.c_str());

        if (!ReadWholeFile(fileSystemPath.c_str(), jsonText))
        {
            if (errorMessage) *errorMessage = "failed to open map file for reading";
            return false;
        }

        // root 値を用意する。
        // rootValue は root 値を保持し、条件を満たすか判定するために使う。
        JsonValue rootValue;
        JsonParser parser(jsonText);

        if (!parser.Parse(rootValue))
        {
            if (errorMessage) *errorMessage = "failed to parse map json";
            return false;
        }

        // 条件 (rootValue.type != JsonValue::TypeObject) を確認する。
        if (rootValue.type != JsonValue::TypeObject)
        {
            if (errorMessage) *errorMessage = "map root is not object";
            return false;
        }

        // loaded マップを用意する。
        // loadedMap は loaded マップを保持し、条件を満たすか判定するために使う。
        MapData loadedMap;
        // layersValue は layers 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* layersValue = nullptr;

        if (!GetObjectValue<JsonValue>(rootValue, "layers", layersValue) || layersValue->type != JsonValue::TypeArray)
        {
            if (errorMessage) *errorMessage = "layers array is missing";
            return false;
        }

        // layersValue->arrayValueの要素数分を順に処理する。各回で Numberを取得する。layer.idを更新する。
        for (const JsonValue& layerValue : layersValue->arrayValue)
        {
            if (layerValue.type != JsonValue::TypeObject) continue;

            // レイヤーを用意する。
            // layer は レイヤーを保持し、EnsureLayerHeights に渡すときに使う。
            TerrainLayer layer;
            // number は numberを保持し、条件を満たすか判定するために使う。
            double number = 0.0;
            // boolValue は bool 値のフラグ。条件分岐の切り替えに使う。
            bool boolValue = false;
            GetNumber(layerValue, "id", number); layer.id = static_cast<int>(number);
            GetNumber(layerValue, "layerDepth", number); layer.layerDepth = static_cast<float>(number);

            if (GetNumber(layerValue, "baseWorldY", number)) layer.baseWorldY = static_cast<float>(number);
            GetNumber(layerValue, "gridWidth", number); layer.gridWidth = static_cast<int>(number);
            GetNumber(layerValue, "gridHeight", number); layer.gridHeight = static_cast<int>(number);
            GetNumber(layerValue, "cellSize", number); layer.cellSize = static_cast<float>(number);
            GetNumber(layerValue, "groundTextureId", number); layer.groundTextureId = static_cast<int>(number);

            if (GetBool(layerValue, "visible", boolValue)) layer.visible = boolValue;
            if (GetBool(layerValue, "locked", boolValue)) layer.locked = boolValue;
            if (GetBool(layerValue, "previewOnly", boolValue)) layer.previewOnly = boolValue;

            // * centerValueを用意する。
            // centerValue は 中心 値を保持し、条件を満たすか判定するために使う。
            const JsonValue* centerValue = nullptr;

            if (GetObjectValue<JsonValue>(layerValue, "center", centerValue) && centerValue->type == JsonValue::TypeObject)
            {
                GetNumber(*centerValue, "x", number); layer.center.x = static_cast<float>(number);
                GetNumber(*centerValue, "z", number); layer.center.z = static_cast<float>(number);
            }

            // * heightsValueを用意する。
            // heightsValue は heights 値を保持し、条件を満たすか判定するために使う。
            const JsonValue* heightsValue = nullptr;

            if (GetObjectValue<JsonValue>(layerValue, "heights", heightsValue) && heightsValue->type == JsonValue::TypeArray)
            {
                layer.heights.reserve(heightsValue->arrayValue.size());

                // heightsValue->arrayValueの要素数分を順に処理する。各回で push_backを処理する。
                for (const JsonValue& heightValue : heightsValue->arrayValue)
                {
                    layer.heights.push_back(heightValue.type == JsonValue::TypeNumber ? static_cast<float>(heightValue.numberValue) : 0.0f);
                }
            }

            // * cellFlagsValueを用意する。
            // cellFlagsValue は セル フラグ 値を保持し、条件を満たすか判定するために使う。
            const JsonValue* cellFlagsValue = nullptr;

            if (GetObjectValue<JsonValue>(layerValue, "cellAttributeFlags", cellFlagsValue) && cellFlagsValue->type == JsonValue::TypeArray)
            {
                layer.cellAttributeFlags.reserve(cellFlagsValue->arrayValue.size());

                // cellFlagsValue->arrayValueの要素数分を順に処理する。各回で push_backを処理する。
                for (const JsonValue& cellFlagValue : cellFlagsValue->arrayValue)
                {
                    layer.cellAttributeFlags.push_back(cellFlagValue.type == JsonValue::TypeNumber ? static_cast<std::uint32_t>(cellFlagValue.numberValue) : CellAttributeNone);
                }
            }

            // * cellGroundTexturesValueを用意する。
            // cellGroundTexturesValue は セル Ground Textures 値を保持し、条件を満たすか判定するために使う。
            const JsonValue* cellGroundTexturesValue = nullptr;

            if (GetObjectValue<JsonValue>(layerValue, "cellGroundTextureIds", cellGroundTexturesValue) &&
                cellGroundTexturesValue->type == JsonValue::TypeArray)
            {
                layer.cellGroundTextureIds.reserve(cellGroundTexturesValue->arrayValue.size());

                // cellGroundTexturesValue->arrayValueの要素数分を順に処理する。各回で push_backを処理する。
                for (const JsonValue& textureValue : cellGroundTexturesValue->arrayValue)
                {
                    layer.cellGroundTextureIds.push_back(
                        textureValue.type == JsonValue::TypeNumber
                        ? static_cast<int>(textureValue.numberValue)
                        : layer.groundTextureId);
                }
            }

            // * vertexEnabledValueを用意する。
            // vertexEnabledValue は 頂点 有効 値を保持し、条件を満たすか判定するために使う。
            const JsonValue* vertexEnabledValue = nullptr;

            if (GetObjectValue<JsonValue>(layerValue, "vertexEnabled", vertexEnabledValue) && vertexEnabledValue->type == JsonValue::TypeArray)
            {
                layer.vertexEnabled.reserve(vertexEnabledValue->arrayValue.size());

                // vertexEnabledValue->arrayValueの要素数分を順に処理する。各回で push_backを処理する。
                for (const JsonValue& enabledValue : vertexEnabledValue->arrayValue)
                {
                    layer.vertexEnabled.push_back((enabledValue.type == JsonValue::TypeNumber && enabledValue.numberValue == 0.0) ? 0u : 1u);
                }
            }

            // Ensure レイヤー Heightsを処理する。
            EnsureLayerHeights(layer);
            EnsureLayerVertexEnabled(layer);
            EnsureLayerCellAttributes(layer);
            EnsureLayerCellGroundTextures(layer);
            loadedMap.terrainLayers.push_back(layer);
        }

        // 条件 (loadedMap.terrainLayers.empty()) を確認する。
        if (loadedMap.terrainLayers.empty())
        {
            if (errorMessage) *errorMessage = "no terrain layers found";
            return false;
        }

        // fallback レイヤー IDを用意する。
        // fallbackLayerId は fallback レイヤー IDを保持し、NormalizeLayerPoint に渡すときに使う。
        const int fallbackLayerId = loadedMap.terrainLayers.front().id;

        // * startPointValueを用意する。
        // startPointValue は 開始 地点 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* startPointValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "playerStartPoint", startPointValue) && startPointValue->type == JsonValue::TypeObject)
        {
            // number は numberを保持し、条件を満たすか判定するために使う。
            double number = 0.0;
            GetNumber(*startPointValue, "x", number); loadedMap.playerStartPoint.xz.x = static_cast<float>(number);
            GetNumber(*startPointValue, "z", number); loadedMap.playerStartPoint.xz.z = static_cast<float>(number);
            GetNumber(*startPointValue, "layerId", number); loadedMap.playerStartPoint.layerId = static_cast<int>(number);
        }
        else
        {
            loadedMap.playerStartPoint = { { 0.0f, 0.0f }, fallbackLayerId };
        }

        // * returnPointValueを用意する。
        // returnPointValue は return 地点 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* returnPointValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "returnPoint", returnPointValue) && returnPointValue->type == JsonValue::TypeObject)
        {
            // number は numberを保持し、条件を満たすか判定するために使う。
            double number = 0.0;
            GetNumber(*returnPointValue, "x", number); loadedMap.returnPoint.xz.x = static_cast<float>(number);
            GetNumber(*returnPointValue, "z", number); loadedMap.returnPoint.xz.z = static_cast<float>(number);
            GetNumber(*returnPointValue, "layerId", number); loadedMap.returnPoint.layerId = static_cast<int>(number);
        }
        else
        {
            loadedMap.returnPoint = loadedMap.playerStartPoint;
        }

        // auto Fall 開始 高さを用意する。
        // autoFallStartHeight は auto Fall 開始 高さを保持し、条件を満たすか判定するために使う。
        double autoFallStartHeight = 0.0;

        if (GetNumber(rootValue, "autoFallStartHeight", autoFallStartHeight))
        {
            loadedMap.autoFallStartHeight = static_cast<float>(autoFallStartHeight);
        }

        // * pieceNamesValueを用意する。
        // pieceNamesValue は 小ステージ Names 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* pieceNamesValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "pieceNames", pieceNamesValue) && pieceNamesValue->type == JsonValue::TypeArray)
        {
            // pieceNamesValue->arrayValueの要素数分を順に処理する。各回で push_backを処理する。
            for (const JsonValue& val : pieceNamesValue->arrayValue)
            {
                if (val.type == JsonValue::TypeString)
                {
                    loadedMap.pieceNames.push_back(val.stringValue);
                }
            }
        }

        // * ropesValueを用意する。
        // ropesValue は ropes 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* ropesValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "ropes", ropesValue) && ropesValue->type == JsonValue::TypeArray)
        {
            // ropesValue->arrayValueの要素数分を順に処理する。各回で rope.topXZ.xを更新する。rope.topXZ.zを更新する。
            for (const JsonValue& ropeValue : ropesValue->arrayValue)
            {
                if (ropeValue.type != JsonValue::TypeObject) continue;

                // ロープを用意する。
                // rope は ロープを保持し、条件を満たすか判定するために使う。
                RopePoint rope;
                // number は numberを保持し、条件を満たすか判定するために使う。
                double number = 0.0;
                // hasTopX は has Top X座標のフラグ。条件分岐の切り替えに使う。
                const bool hasTopX = GetNumber(ropeValue, "topX", number);

                if (hasTopX) rope.topXZ.x = static_cast<float>(number);
                // hasTopZ は has Top Z座標のフラグ。条件分岐の切り替えに使う。
                const bool hasTopZ = GetNumber(ropeValue, "topZ", number);

                if (hasTopZ) rope.topXZ.z = static_cast<float>(number);
                // hasBottomX は has Bottom X座標のフラグ。条件分岐の切り替えに使う。
                const bool hasBottomX = GetNumber(ropeValue, "bottomX", number);

                if (hasBottomX) rope.bottomXZ.x = static_cast<float>(number);
                // hasBottomZ は has Bottom Z座標のフラグ。条件分岐の切り替えに使う。
                const bool hasBottomZ = GetNumber(ropeValue, "bottomZ", number);

                if (hasBottomZ) rope.bottomXZ.z = static_cast<float>(number);
                if (!hasTopX || !hasTopZ || !hasBottomX || !hasBottomZ)
                {
                    GetNumber(ropeValue, "x", number);
                    rope.topXZ.x = rope.bottomXZ.x = static_cast<float>(number);
                    GetNumber(ropeValue, "z", number);
                    rope.topXZ.z = rope.bottomXZ.z = static_cast<float>(number);
                }

                GetNumber(ropeValue, "topLayerId", number); rope.topLayerId = static_cast<int>(number);
                GetNumber(ropeValue, "bottomLayerId", number); rope.bottomLayerId = static_cast<int>(number);
                loadedMap.ropes.push_back(rope);
            }
        }

        // * floorWalkConnectionsValueを用意する。
        // floorWalkConnectionsValue は 床 Walk Connections 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* floorWalkConnectionsValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "floorWalkConnections", floorWalkConnectionsValue) &&
            floorWalkConnectionsValue->type == JsonValue::TypeArray)
        {
            // floorWalkConnectionsValue->arrayValueの要素数分を順に処理する。各回で Numberを取得する。connection.fromXZ.xを更新する。
            for (const JsonValue& value : floorWalkConnectionsValue->arrayValue)
            {
                if (value.type != JsonValue::TypeObject) continue;
                // connection は connectionを保持し、条件を満たすか判定するために使う。
                FloorWalkConnection connection;
                // number は numberを保持し、条件を満たすか判定するために使う。
                double number = 0.0;
                GetNumber(value, "fromX", number); connection.fromXZ.x = static_cast<float>(number);
                GetNumber(value, "fromZ", number); connection.fromXZ.z = static_cast<float>(number);
                GetNumber(value, "toX", number); connection.toXZ.x = static_cast<float>(number);
                GetNumber(value, "toZ", number); connection.toXZ.z = static_cast<float>(number);
                GetNumber(value, "fromLayerId", number); connection.fromLayerId = static_cast<int>(number);
                GetNumber(value, "toLayerId", number); connection.toLayerId = static_cast<int>(number);
                loadedMap.floorWalkConnections.push_back(connection);
            }
        }

        // * layerGatesValueを用意する。
        // layerGatesValue は レイヤー Gates 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* layerGatesValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "layerGates", layerGatesValue) && layerGatesValue->type == JsonValue::TypeArray)
        {
            // layerGatesValue->arrayValueの要素数分を順に処理する。各回で Stringを取得する。gate.isEntryを更新する。
            for (const JsonValue& gateValue : layerGatesValue->arrayValue)
            {
                if (gateValue.type != JsonValue::TypeObject) continue;
                // gate は gateを保持し、条件を満たすか判定するために使う。
                LayerGatePoint gate;
                // role は roleを保持し、条件を満たすか判定するために使う。
                std::string role;
                // number は numberを保持し、条件を満たすか判定するために使う。
                double number = 0.0;
                GetString(gateValue, "role", role); gate.isEntry = role == "entry";
                GetNumber(gateValue, "ropeX", number); gate.ropeXZ.x = static_cast<float>(number);
                GetNumber(gateValue, "ropeZ", number); gate.ropeXZ.z = static_cast<float>(number);
                GetNumber(gateValue, "loadX", number); gate.loadXZ.x = static_cast<float>(number);
                GetNumber(gateValue, "loadZ", number); gate.loadXZ.z = static_cast<float>(number);
                GetNumber(gateValue, "layerId", number); gate.layerId = static_cast<int>(number);
                loadedMap.layerGates.push_back(gate);
            }
        }

        // * environmentObjectsValueを用意する。
        // environmentObjectsValue は 環境 Objects 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* environmentObjectsValue = nullptr;
        // basesValue は bases 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* basesValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "bases", basesValue) && basesValue->type == JsonValue::TypeArray)
        {
            // basesValue->arrayValueの要素数分を順に処理する。各回で Stringを取得する。base.typeを更新する。
            for (const JsonValue& baseValue : basesValue->arrayValue)
            {
                if (baseValue.type != JsonValue::TypeObject) continue;
                // base は baseを作業値として保持し、処理中に更新する。
                BasePoint base;
                // type は typeを保持し、条件を満たすか判定するために使う。
                std::string type;
                // number は numberを保持し、条件を満たすか判定するために使う。
                double number = 0.0;
                GetString(baseValue, "type", type);
                base.type = type == "forward_base" ? BaseType::ForwardBase : BaseType::SecondBase;
                GetNumber(baseValue, "x", number); base.xz.x = static_cast<float>(number);
                GetNumber(baseValue, "z", number); base.xz.z = static_cast<float>(number);
                GetNumber(baseValue, "layerId", number); base.layerId = static_cast<int>(number);

                if (GetNumber(baseValue, "footprintCells", number)) base.footprintCells = static_cast<int>(number);
                if (GetNumber(baseValue, "modelOffsetX", number)) base.modelOffsetX = static_cast<float>(number);
                if (GetNumber(baseValue, "modelOffsetY", number)) base.modelOffsetY = static_cast<float>(number);
                if (GetNumber(baseValue, "modelOffsetZ", number)) base.modelOffsetZ = static_cast<float>(number);
                loadedMap.bases.push_back(base);
            }
        }

        // 条件 (GetObjectValue<JsonValue>(rootValue, "environmentObjects", environmentObjectsValu など を確認する。
        if (GetObjectValue<JsonValue>(rootValue, "environmentObjects", environmentObjectsValue) &&
            environmentObjectsValue->type == JsonValue::TypeArray)
        {
            // environmentObjectsValue->arrayValueの要素数分を順に処理する。各回で Stringを取得する。Numberを取得する。
            for (const JsonValue& objectValue : environmentObjectsValue->arrayValue)
            {
                if (objectValue.type != JsonValue::TypeObject) continue;
                // object は オブジェクトを保持し、条件を満たすか判定するために使う。
                EnvironmentObject object;
                // number は numberを保持し、条件を満たすか判定するために使う。
                double number = 0.0;
                GetString(objectValue, "modelId", object.modelId);
                GetNumber(objectValue, "x", number); object.xz.x = static_cast<float>(number);
                GetNumber(objectValue, "z", number); object.xz.z = static_cast<float>(number);
                GetNumber(objectValue, "layerId", number); object.layerId = static_cast<int>(number);

                if (GetNumber(objectValue, "scaleX", number)) object.scaleX = static_cast<float>(number);
                if (GetNumber(objectValue, "scaleY", number)) object.scaleY = static_cast<float>(number);
                if (GetNumber(objectValue, "scaleZ", number)) object.scaleZ = static_cast<float>(number);
                if (GetNumber(objectValue, "offsetY", number)) object.offsetY = static_cast<float>(number);
                GetBool(objectValue, "followTerrain", object.followTerrain);

                if (GetNumber(objectValue, "worldY", number)) object.worldY = static_cast<float>(number);
                if (GetNumber(objectValue, "rotationQuarterTurns", number)) object.rotationQuarterTurns = static_cast<int>(number);
                GetBool(objectValue, "footprintAnchored", object.footprintAnchored);
                GetBool(objectValue, "pointLightEnabled", object.pointLightEnabled);

                if (GetNumber(objectValue, "pointLightOffsetY", number)) object.pointLightOffsetY = static_cast<float>(number);
                if (GetNumber(objectValue, "pointLightColorR", number)) object.pointLightColorR = static_cast<float>(number);
                if (GetNumber(objectValue, "pointLightColorG", number)) object.pointLightColorG = static_cast<float>(number);
                if (GetNumber(objectValue, "pointLightColorB", number)) object.pointLightColorB = static_cast<float>(number);
                if (GetNumber(objectValue, "pointLightIntensity", number)) object.pointLightIntensity = static_cast<float>(number);
                if (GetNumber(objectValue, "pointLightRange", number)) object.pointLightRange = static_cast<float>(number);
                loadedMap.environmentObjects.push_back(object);
            }
        }

        // * boxesValueを用意する。
        // boxesValue は boxes 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* boxesValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "collisionBoxes", boxesValue))
        {
            if (boxesValue->type != JsonValue::TypeArray)
            {
                if (errorMessage) *errorMessage = "collisionBoxes must be an array";
                return false;
            }

            // ids は idsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
            std::set<std::string> ids;

            // boxesValue->arrayValueの要素数分を順に処理する。各回で *errorMessageを更新する。*fields[index]を更新する。
            for (const JsonValue& value : boxesValue->arrayValue)
            {
                // box は boxを保持し、GetString に渡すときに使う。
                CollisionBox box;
                // role は roleを保持し、条件を満たすか判定するために使う。
                std::string role;

                if (!GetString(value, "id", box.id) || box.id.empty() || !ids.insert(box.id).second ||
                    !GetString(value, "role", role))
                {
                    if (errorMessage) *errorMessage = "collision box ID or role is invalid";
                    return false;
                }

                // fields は fieldsを作業値として保持し、処理中に更新する。
                float* fields[] = { &box.centerX, &box.centerY, &box.centerZ,
                    &box.sizeX, &box.sizeY, &box.sizeZ, &box.rotationYDegrees };
                // names は namesを保持し、GetNumber に渡すときに使う。
                const char* names[] = { "centerX", "centerY", "centerZ",
                    "sizeX", "sizeY", "sizeZ", "rotationYDegrees" };
                // indexが7未満の範囲を順に処理する。各回で *errorMessageを更新する。*fields[index]を更新する。
                // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int index = 0; index < 7; ++index)
                {
                    // number は numberを保持し、条件を満たすか判定するために使う。
                    double number = 0.0;

                    if (!GetNumber(value, names[index], number) || !std::isfinite(number) ||
                        !std::isfinite(static_cast<float>(number)) ||
                        (index >= 3 && index <= 5 && static_cast<float>(number) <= 0.0f))
                    {
                        if (errorMessage) *errorMessage = "collision box position, size or rotation is invalid";
                        return false;
                    }

                    *fields[index] = static_cast<float>(number);
                }

                if (role == "floor") box.role = CollisionBoxRole::Floor;
                else if (role == "wall") box.role = CollisionBoxRole::Wall;
                else if (role == "ceiling") box.role = CollisionBoxRole::Ceiling;
                else if (role != "solid")
                {
                    if (errorMessage) *errorMessage = "unknown collision box role";
                    return false;
                }

                loadedMap.collisionBoxes.push_back(box);
            }
        }

        // * miningPointsValueを用意する。
        // miningPointsValue は mining 地点一覧 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* miningPointsValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "miningPoints", miningPointsValue) && miningPointsValue->type == JsonValue::TypeArray)
        {
            // miningPointsValue->arrayValueの要素数分を順に処理する。各回で Numberを取得する。point.xz.xを更新する。
            for (const JsonValue& pointValue : miningPointsValue->arrayValue)
            {
                if (pointValue.type != JsonValue::TypeObject) continue;

                // 地点を用意する。
                // point は 地点を保持し、条件を満たすか判定するために使う。
                MiningPoint point;
                // number は numberを保持し、条件を満たすか判定するために使う。
                double number = 0.0;
                // boolValue は bool 値のフラグ。条件分岐の切り替えに使う。
                bool boolValue = false;
                GetNumber(pointValue, "x", number); point.xz.x = static_cast<float>(number);
                GetNumber(pointValue, "z", number); point.xz.z = static_cast<float>(number);
                GetNumber(pointValue, "layerId", number); point.layerId = static_cast<int>(number);
                GetNumber(pointValue, "visualType", number); point.visualType = static_cast<int>(number);

                if (GetBool(pointValue, "discovered", boolValue)) point.discovered = boolValue;
                if (GetBool(pointValue, "enabled", boolValue)) point.enabled = boolValue;
                if (GetBool(pointValue, "respawnCandidate", boolValue)) point.respawnCandidate = boolValue;
                GetString(pointValue, "relicName", point.relicName);
                loadedMap.miningPoints.push_back(point);
            }
        }

        // * fishingPointsValueを用意する。
        // fishingPointsValue は fishing 地点一覧 値を保持し、条件を満たすか判定するために使う。
        const JsonValue* fishingPointsValue = nullptr;

        if (GetObjectValue<JsonValue>(rootValue, "fishingPoints", fishingPointsValue) && fishingPointsValue->type == JsonValue::TypeArray)
        {
            // fishingPointsValue->arrayValueの要素数分を順に処理する。各回で Numberを取得する。point.xz.xを更新する。
            for (const JsonValue& pointValue : fishingPointsValue->arrayValue)
            {
                if (pointValue.type != JsonValue::TypeObject) continue;
                // point は 地点を保持し、条件を満たすか判定するために使う。
                FishingPoint point;
                // number は numberを保持し、条件を満たすか判定するために使う。
                double number = 0.0;
                // boolValue は bool 値のフラグ。条件分岐の切り替えに使う。
                bool boolValue = false;
                GetNumber(pointValue, "x", number); point.xz.x = static_cast<float>(number);
                GetNumber(pointValue, "z", number); point.xz.z = static_cast<float>(number);
                GetNumber(pointValue, "layerId", number); point.layerId = static_cast<int>(number);

                if (GetBool(pointValue, "lake", boolValue)) point.lake = boolValue;
                GetString(pointValue, "id", point.id);
                loadedMap.fishingPoints.push_back(point);
            }
        }

        // レイヤー 地点を正規化する。
        NormalizeLayerPoint(loadedMap.playerStartPoint, loadedMap, fallbackLayerId);
        NormalizeLayerPoint(loadedMap.returnPoint, loadedMap, fallbackLayerId);

        // loadedMap.ropesの要素数分を順に処理する。各回で rope.topLayerIdを更新する。rope.bottomLayerIdを更新する。
        for (RopePoint& rope : loadedMap.ropes)
        {
            if (FindLayerIndexById(loadedMap, rope.topLayerId) < 0) rope.topLayerId = fallbackLayerId;
            if (FindLayerIndexById(loadedMap, rope.bottomLayerId) < 0) rope.bottomLayerId = fallbackLayerId;
        }

        // loadedMap.floorWalkConnectionsの要素数分を順に処理する。各回で connection.fromLayerIdを更新する。connection.toLayerIdを更新する。
        for (FloorWalkConnection& connection : loadedMap.floorWalkConnections)
        {
            if (FindLayerIndexById(loadedMap, connection.fromLayerId) < 0) connection.fromLayerId = fallbackLayerId;
            if (FindLayerIndexById(loadedMap, connection.toLayerId) < 0) connection.toLayerId = fallbackLayerId;
        }

        // loadedMap.miningPointsの要素数分を順に処理する。各回で point.layerIdを更新する。
        for (MiningPoint& point : loadedMap.miningPoints)
        {
            if (FindLayerIndexById(loadedMap, point.layerId) < 0) point.layerId = fallbackLayerId;
        }

        // loadedMap.fishingPointsの要素数分を順に処理する。各回で point.layerIdを更新する。
        for (FishingPoint& point : loadedMap.fishingPoints)
        {
            if (FindLayerIndexById(loadedMap, point.layerId) < 0) point.layerId = fallbackLayerId;
        }

        // loadedMap.environmentObjectsの要素数分を順に処理する。各回で object.layerIdを更新する。
        for (EnvironmentObject& object : loadedMap.environmentObjects)
        {
            if (FindLayerIndexById(loadedMap, object.layerId) < 0) object.layerId = fallbackLayerId;
        }

        // loadedMap.layerGatesの要素数分を順に処理する。各回で gate.layerIdを更新する。
        for (LayerGatePoint& gate : loadedMap.layerGates)
        {
            if (FindLayerIndexById(loadedMap, gate.layerId) < 0) gate.layerId = fallbackLayerId;
        }

        // out マップ データを更新する。
        outMapData = loadedMap;
        return true;
    }
}
