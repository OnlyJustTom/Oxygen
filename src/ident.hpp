//
// Created by tfdel on 04/09/2026.
//

#ifndef OXYGEN_IDENT_HPP
#define OXYGEN_IDENT_HPP

#include <algorithm>
#include <string>

class ident{
public:
    // Sentinel namespace for `global` declarations - visible from every file/namespace
    // regardless of where they're referenced. Safe as a sentinel because real
    // namespace/identifier names are lexed via isalpha/isalnum only (see
    // Tokenizer::tokenize), so a user-declared namespace can never contain '_'
    // and therefore can never collide with this string.
    static constexpr const char* GLOBAL_NAMESPACE = "__GLOBAL__";

    struct ResolvedIdent {
        std::string ns;
        std::string name;
    };

    static std::string composeQualifiedIdentifier(const std::string& ns, const std::string& name) {
        if (ns.empty()) {
            return name;
        }
        return ns + "/" + name;
    }

    static ResolvedIdent decodeQualifiedIdentifier(const std::string& qualifiedIdent, const std::string& fallbackNamespace) {
        const size_t lastSlash = qualifiedIdent.find_last_of('/');
        if (lastSlash == std::string::npos) {
            return ResolvedIdent{.ns = fallbackNamespace, .name = qualifiedIdent};
        }
        return ResolvedIdent{
            .ns = qualifiedIdent.substr(0, lastSlash),
            .name = qualifiedIdent.substr(lastSlash + 1)
        };
    }

    // Turns a qualified identifier ("ns/sub/name") into a valid NASM label
    // ("ns_sub_name"). '/' is the only separator a qualified identifier ever
    // contains (namespace/file segments and identifiers are alphanumeric-only -
    // see Tokenizer::tokenize's isalpha/isalnum lexing), so this substitution is
    // injective: two distinct qualified names can never collide on their mangled
    // label. Used identically at both a function's label definition (genFunction)
    // and every call site that references it (emitCall), so they always agree.
    static std::string mangleLabel(const std::string& qualifiedName) {
        std::string mangled = qualifiedName;
        std::replace(mangled.begin(), mangled.end(), '/', '_');
        return mangled;
    }
};

#endif //OXYGEN_IDENT_HPP
