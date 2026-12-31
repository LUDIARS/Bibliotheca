// Domain: screens
#include "screens/panel_screen.h"

#include <cstddef>
#include <optional>
#include <string>

namespace bibliotheca::screens {
namespace {

using portus::Json;
using portus::markup::html;
using portus::markup::Html;

// 宣言の "{項目|変え方}" の 1 つ
struct FieldView {
    std::string_view name;
    std::string_view filter;
};

std::string text_of(const Json& value) {
    if (value.is_null()) return {};
    return value.is_string() ? value.as_string() : value.dump();
}

FieldView read_field(std::string_view text) {
    const std::size_t bar = text.find('|');
    if (bar == std::string_view::npos) return {.name = text, .filter = {}};
    return {.name = text.substr(0, bar), .filter = text.substr(bar + 1)};
}

// "{…}" の所と、ほかの文字の所を、前から順に渡す
template <class OnText, class OnField>
void read_template(std::string_view source, const OnText& on_text, const OnField& on_field) {
    while (!source.empty()) {
        const std::size_t open = source.find('{');
        const std::size_t close = source.find('}', open == std::string_view::npos ? 0 : open);
        if (open == std::string_view::npos || close == std::string_view::npos) {
            on_text(source);
            return;
        }
        on_text(source.substr(0, open));
        on_field(read_field(source.substr(open + 1, close - open - 1)));
        source.remove_prefix(close + 1);
    }
}

Html fill(const std::string& source, const Json& record) {
    Html made;
    read_template(
        source, [&](std::string_view text) { made += html("{}", text); },
        [&](FieldView field) {
            const std::string value = text_of(record.at(field.name));
            made += field.filter == "datetime" && !value.empty()
                        ? html(R"(<time datetime="{}">{}</time>)", value, value)
                        : html("{}", value);
        });
    return made;
}

// 送り先のパス。":id" のような所に、値を符号化せずに入れるので、番号だけを通す
std::optional<std::string> action_path(const PanelView& view, const Json& action,
                                       const Json& record) {
    for (const Json& endpoint : view.manifest.at("data").items()) {
        if (endpoint.at("id") != action.at("dataId")) continue;
        std::string path = endpoint.at("path").as_string();
        for (const auto& [name, source] : action.at("params").members()) {
            std::string value;
            read_template(
                source.as_string(), [&](std::string_view text) { value += text; },
                [&](FieldView field) { value += text_of(record.at(field.name)); });
            const std::string place = ":" + name;
            const std::size_t at = path.find(place);
            if (at == std::string::npos || value.empty() ||
                value.find_first_not_of("0123456789") != std::string::npos) {
                return std::nullopt;
            }
            path.replace(at, place.size(), value);
        }
        return path;
    }
    return std::nullopt;
}

Html actions_of(const PanelView& view, const Json& item, const Json& record) {
    Html buttons;
    for (const Json& action : item.at("actions").items()) {
        if (action.at("requires") == Json("admin") && !view.is_admin) continue;
        const std::optional<std::string> path = action_path(view, action, record);
        if (!path) continue;
        buttons += html(R"(<button type="button" class="corpus-button" data-post="{}")"
                        R"( data-confirm="{}" data-success="{}">{}</button>)",
                        *path, action.at("confirm").as_string(), action.at("success").as_string(),
                        action.at("label").as_string());
    }
    return buttons;
}

Html list(const PanelView& view, const Json& component) {
    const Json answer = view.read(component.at("dataSource").as_string());
    const Json& records = answer.at(component.at("itemsPath").as_string());
    if (records.items().empty()) {
        return html(R"(<p class="corpus-list-empty">{}</p>)", component.at("empty").as_string());
    }
    const Json& item = component.at("item");
    Html rows;
    for (const Json& record : records.items()) {
        rows += html(R"(<li class="corpus-list-item"><div class="corpus-list-title">{}</div>)"
                     R"(<div class="corpus-list-subtitle">{}</div>)"
                     R"(<div class="corpus-list-meta">{}</div>{}</li>)",
                     fill(item.at("title").as_string(), record),
                     fill(item.at("subtitle").as_string(), record),
                     fill(item.at("meta").as_string(), record), actions_of(view, item, record));
    }
    return html(R"(<ul class="corpus-list">{}</ul>)", rows);
}

Html input(const Json& field) {
    const std::string& name = field.at("name").as_string();
    constexpr portus::markup::Flag kRequired{"required"};
    const portus::markup::Flag required = kRequired(field.at("required").as_bool());
    if (field.at("input") == Json("select")) {
        Html options;
        for (const Json& option : field.at("options").items()) {
            options += html(R"(<option value="{}">{}</option>)", option.at("value").as_string(),
                            option.at("label").as_string());
        }
        return html(R"(<select name="{}" {}>{}</select>)", name, required, options);
    }
    constexpr double kLongest = 1000;
    return html(R"(<input name="{}" type="{}" maxlength="{}" {}>)", name,
                field.at("input") == Json("date") ? "date" : "text",
                static_cast<int>(field.at("maxLength").as_number(kLongest)), required);
}

Html form(const PanelView& view, const Json& component) {
    const Json& submit = component.at("submit");
    const std::optional<std::string> path = action_path(view, submit, Json::object());
    if (!path) return {};
    Html fields;
    for (const Json& field : component.at("fields").items()) {
        fields += html(R"(<label class="corpus-form-field"><span>{}</span>{}</label>)",
                       field.at("label").as_string(), input(field));
    }
    return html(R"(<form class="corpus-form" data-submit="{}" data-success="{}">{})"
                R"(<button class="corpus-button">送信</button></form>)",
                *path, submit.at("success").as_string(), fields);
}

Html component_of(const PanelView& view, const Json& component) {
    const std::string& type = component.at("type").as_string();
    if (type == "list") return list(view, component);
    if (type == "form") return form(view, component);
    return {};
}

} // namespace

Html panel(const PanelView& view) {
    Html made;
    for (const Json& shown : view.manifest.at("panels").items()) {
        const Json& descriptor = shown.at("ui");
        made +=
            html(R"(<h2 class="corpus-panel-title">{}</h2>)", descriptor.at("title").as_string());
        for (const Json& section : descriptor.at("sections").items()) {
            Html components;
            for (const Json& component : section.at("components").items())
                components += component_of(view, component);
            made +=
                html(R"(<section class="corpus-section"><h3 class="corpus-section-title">{}</h3>)"
                     R"({}<p class="corpus-status"></p></section>)",
                     section.at("title").as_string(), components);
        }
    }
    return made;
}

} // namespace bibliotheca::screens
