#include "db/database.hpp"
#include "infra/app_config.hpp"
#include "test_fixtures.hpp"

// Stubs for symbols referenced by activity_helpers.cpp but not exercised in unit tests.

std::optional<std::string> Database::get_app_setting(const std::string &, bool, const std::string &)
{
    return std::nullopt;
}

namespace app_config
{
    const std::vector<SettingDef> &definitions()
    {
        static const std::vector<SettingDef> empty;
        return empty;
    }

    std::optional<std::string> get(Database &, const std::string &key)
    {
        const auto &values = test_app_settings();
        auto it = values.find(key);
        if (it == values.end())
            return std::nullopt;
        return it->second;
    }

    std::string get_or(Database &db, const std::string &key, const std::string &fallback)
    {
        auto value = get(db, key);
        return value ? *value : fallback;
    }

    int get_int_or(Database &, const std::string &, int fallback, int, int)
    {
        return fallback;
    }
}

std::map<std::string, std::string> &test_app_settings()
{
    static std::map<std::string, std::string> values;
    return values;
}
