// Format the content of the automatically converted .toml file.

#ifndef VENTUSGEN_COMPAT_COMMENTS_H
#define VENTUSGEN_COMPAT_COMMENTS_H

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "../core/utils.h"

namespace ventusgen::compat {

    inline std::string format_toml_comments(const std::string& toml_content)
    {
        // Helper function to compare strings ignoring case
        auto iequals = [](const std::string& a, const std::string& b) {
            return std::ranges::equal(a, b,
                                      [](const char c1, const char c2) {
                                          return std::tolower(static_cast<unsigned char>(c1))
                                              == std::tolower(static_cast<unsigned char>(c2));});
        };

        struct LineInfo
        {
            bool has_inline_comment = false;
            bool is_kv = false;
            std::string key;
            std::string value;
            std::string comment;
            std::string prefix;
        };

        // Split using the provided split_by_newline
        std::vector<std::string> raw_lines = utils::split_by_newline(toml_content);

        // If the original string ends with a newline, split_by_newline will produce an extra empty string element
        // To remain consistent with the original std::getline behavior, remove the extra empty line generated at the end
        if (!toml_content.empty() && toml_content.back() == '\n' && !raw_lines.empty() && raw_lines.back().empty()) { raw_lines.pop_back(); }

        std::vector<LineInfo> lines;

        // Phase 1: Line-by-line parsing and key removal
        for (const auto& line : raw_lines) {
            LineInfo info;

            // Find the first '#' not wrapped in quotes as the start of the inline comment
            size_t hash_pos = std::string::npos;
            bool in_single_quote = false;
            bool in_double_quote = false;
            for (size_t i = 0; i < line.length(); ++i) {
                char c = line[i];
                if (c == '\'' && !in_double_quote) in_single_quote = !in_single_quote;
                else if (c == '"' && !in_single_quote) in_double_quote = !in_double_quote;
                else if (c == '#' && !in_single_quote && !in_double_quote) {
                    hash_pos = i;
                    break;
                }
            }

            if (hash_pos == std::string::npos) {
                info.has_inline_comment = false;
                info.prefix = utils::trim_chars(line);
                lines.push_back(info);
                continue;
            }

            info.has_inline_comment = true;
            info.prefix = utils::trim_chars(line.substr(0, hash_pos));
            info.comment = utils::trim_chars(line.substr(hash_pos + 1));

            // Check if it is a key-value pair (contains '=')
            size_t eq_pos = info.prefix.find('=');
            if (eq_pos != std::string::npos) {
                info.is_kv = true;
                info.key = utils::trim_chars(info.prefix.substr(0, eq_pos));
                info.value = utils::trim_chars(info.prefix.substr(eq_pos + 1));

                // If the key is quoted, remove the quotes for easier comparison
                if (info.key.size() >= 2 && ((info.key.front() == '"' && info.key.back() == '"') || (
                    info.key.front() == '\'' && info.key.back() == '\''))) { info.key = info.key.substr(1, info.key.size() - 2); }

                // If the comment starts with this key (ignoring case), remove it and the following delimiters
                if (info.comment.size() >= info.key.size() &&
                    iequals(info.comment.substr(0, info.key.size()), info.key)) {
                    size_t idx = info.key.size();

                    // Check if what follows immediately is a space or common delimiter to avoid accidentally removing words with similar prefixes
                    bool is_word_boundary = (idx >= info.comment.size()) ||
                        std::isspace(static_cast<unsigned char>(info.comment[idx])) ||
                        info.comment[idx] == '-' || info.comment[idx] == ':' || info.comment[idx] ==
                        '=';

                    if (is_word_boundary) {
                        // Skip spaces
                        while (idx < info.comment.size() && std::isspace(static_cast<unsigned char>(info.comment[idx])))
                            idx++;
                        // Skip delimiters (-, :, =)
                        if (idx < info.comment.size() && (
                            info.comment[idx] == '-' || info.comment[idx] == ':' || info.comment[idx] == '=')) {
                            idx++;
                            // Skip spaces again after the delimiter
                            while (idx < info.comment.size() && std::isspace(
                                static_cast<unsigned char>(info.comment[idx])))
                                idx++;
                        }
                        info.comment = info.comment.substr(idx);
                    }
                }
            }
            lines.push_back(info);
        }

        // Phase 2: Chunk alignment and string reassembly
        std::string result;
        // Reserve space to reduce reallocations during multiple concatenations
        result.reserve(toml_content.size());

        size_t i = 0;
        while (i < lines.size()) {
            // Lines without inline comments are output directly
            if (!lines[i].has_inline_comment) {
                result += lines[i].prefix;
                result += '\n';
                i++;
                continue;
            }

            // Find consecutive lines with inline comments to form an alignment block
            size_t j = i;
            while (j < lines.size() && lines[j].has_inline_comment) { j++; }

            // 1. Calculate the longest key length in this block (for '=' alignment)
            size_t max_key_len = 0;
            for (size_t k = i; k < j; ++k) {
                if (lines[k].is_kv && lines[k].key.length() > max_key_len) { max_key_len = lines[k].key.length(); }
            }

            // 2. Regenerate the prefix after '=' alignment, and calculate the longest prefix length (for '#' alignment)
            std::vector<std::string> prefixes(j - i);
            size_t max_prefix_len = 0;
            for (size_t k = i; k < j; ++k) {
                std::string p;
                if (lines[k].is_kv) { p = lines[k].key + std::string(max_key_len - lines[k].key.length(), ' ') + "   = " + lines[k].value; }
                else {
                    p = lines[k].prefix; // Non-KV lines (like [Table] headers) do not participate in '=' alignment
                }
                prefixes[k - i] = p;
                if (p.length() > max_prefix_len) { max_prefix_len = p.length(); }
            }

            // 3. Concatenate and output the lines with aligned '#'
            for (size_t k = i; k < j; ++k) {
                const std::string& p = prefixes[k - i];
                const auto& l = lines[k];

                // Only "pure comment lines" (value is empty and comment is not empty) do not have a 4-space indentation
                const bool pure_comment = l.value.empty() && !l.comment.empty();

                result += p;
                result += std::string(max_prefix_len - p.length(), ' ');
                result += (pure_comment ? "#" : "    #");

                if (!l.comment.empty()) {
                    result += ' ';
                    result += l.comment;
                }
                result += '\n';
            }

            i = j;
        }
        return result;
    }

}

#endif // VENTUSGEN_COMPAT_COMMENTS_H
