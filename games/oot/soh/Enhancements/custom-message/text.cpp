#include "text.h"
#include <functional>
#include "z64.h"

Text::Text() = default;

Text::Text(std::string english_, std::string french_, std::string german_)
    : english(std::move(english_)), french(std::move(french_)), german(std::move(german_)), spanish("") {
    // spanish defaults to english text until a translation is provided.
    spanish = english;
}

Text::Text(std::string english_, std::string french_, std::string german_, std::string spanish_)
    : english(std::move(english_)), french(std::move(french_)), german(std::move(german_)),
      spanish(std::move(spanish_)) {
}

Text::Text(std::string english_) : english(std::move(english_)), french(""), german(""), spanish("") {
    // default unprovided languages to english text
    french = spanish = german = english;
}

bool Text::IsMissing(const std::string& translation) {
    return translation.empty() || translation == TODO_TRANSLATE;
}

// Use English where a translation is missing, so text never shows "TranslateThis"
void Text::FillMissingTranslations() {
    for (std::string* translation : { &french, &german, &spanish }) {
        if (IsMissing(*translation)) {
            *translation = english;
        }
    }
}

const std::string& Text::GetEnglish() const {
    return english;
}

const std::string& Text::GetFrench() const {
    return IsMissing(french) ? english : french;
}

const std::string& Text::GetGerman() const {
    return IsMissing(german) ? english : german;
}

const std::string& Text::GetSpanish() const {
    return IsMissing(spanish) ? english : spanish;
}

const std::string& Text::GetForLanguage(uint8_t language) const {
    switch (language) {
        case 0: // LANGUAGE_ENG: changed to resolve #include loops
            return GetEnglish();
        case 2: // LANGUAGE_FRA:
            return GetFrench();
        case 1: // LANGUAGE_GER:
            return GetGerman();
        default:
            return GetEnglish();
    }
}

const std::string& Text::GetRawForLanguage(uint8_t language) const {
    switch (language) {
        case 2: // LANGUAGE_FRA
            return french;
        case 1: // LANGUAGE_GER
            return german;
        default:
            return english;
    }
}

Text Text::operator+(const Text& right) const {
    return Text{
        english + right.GetEnglish(),
        french + right.GetFrench(),
        german + right.GetGerman(),
        spanish + right.GetSpanish(),
    };
}

Text Text::operator+(const std::string& right) const {
    return Text{
        english + right,
        french + right,
        german + right,
        spanish + right,
    };
}

bool Text::operator==(const Text& right) const {
    return english == right.english;
}

bool Text::operator==(const std::string& right) const {
    return english == right || french == right || german == right || spanish == right;
}

bool Text::operator!=(const Text& right) const {
    return !operator==(right);
}

static void replaceAll(std::string& target, const std::string& oldStr, const std::string& replacement) {
    size_t position = target.find(oldStr);
    while (position != std::string::npos) {
        target.replace(position, oldStr.length(), replacement);
        position = target.find(oldStr);
    }
}

void Text::Replace(const std::string& oldStr, const std::string& newStr) {
    for (std::string& str : { std::ref(english), std::ref(french), std::ref(german), std::ref(spanish) }) {
        replaceAll(str, oldStr, newStr);
    }
}

void Text::Replace(const std::string& oldStr, const Text& newText) {
    replaceAll(english, oldStr, newText.GetEnglish());
    replaceAll(french, oldStr, newText.GetFrench());
    replaceAll(german, oldStr, newText.GetGerman());
    replaceAll(spanish, oldStr, newText.GetSpanish());
}
