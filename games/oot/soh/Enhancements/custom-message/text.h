#pragma once

#include <string>
#include <stdint.h>

class Text {
  public:
    Text();
    Text(std::string english_, std::string french_, std::string german_);
    Text(std::string english_, std::string french_, std::string german_, std::string spanish_);
    explicit Text(std::string english_);

    // RSBS: public, where upstream has a file-static helper in text.cpp, because tests call it. A translation is
    // missing when it is empty or still the TODO_TRANSLATE placeholder (include/z64.h).
    static bool IsMissing(const std::string& translation);

    const std::string& GetEnglish() const;
    const std::string& GetFrench() const;
    const std::string& GetGerman() const;
    const std::string& GetSpanish() const;
    const std::string& GetForLanguage(uint8_t language) const;
    // RSBS: the slot itself, with no English stand-in for an empty one (an article slot is empty when the name takes
    // none).
    const std::string& GetRawForLanguage(uint8_t language) const;

    Text operator+(const Text& right) const;
    Text operator+(const std::string& right) const;

    bool operator==(const Text& right) const;
    bool operator==(const std::string& right) const;
    bool operator!=(const Text& right) const;

    void Replace(const std::string& oldStr, const std::string& newStr);
    void Replace(const std::string& oldStr, const Text& newText);

    void FillMissingTranslations();

    std::string english = "";
    std::string french = "";
    std::string german = "";
    std::string spanish = "";
};
