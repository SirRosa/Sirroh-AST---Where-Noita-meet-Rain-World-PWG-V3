// Private Windows-only consent bridge. No credentials enter the application.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
namespace pwg::gp050::operator_issue {
enum class ConsentResult { Pending, Verified, Denied };
class LocalConsent final {
    struct Impl;
    std::unique_ptr<Impl> p_;
public:
    LocalConsent();
    ~LocalConsent();
    LocalConsent(const LocalConsent&)=delete;
    LocalConsent& operator=(const LocalConsent&)=delete;
    // The operator must be at the actual foreground native host window.
    bool begin(const std::wstring& message);
    ConsentResult poll();
    bool bindingCurrent()const;
    uint64_t hostInstance()const;
    // Local-only post-publication receipt. No clipboard, ordinary logging or file.
    bool showLocalReceipt(const std::wstring& message)const;
};
}
