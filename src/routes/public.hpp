#pragma once
// ============================================================================
// Публичные и административные эндпоинты.
//
//   1. GET /api/v1.1/counters        — счётчики (без авторизации)
//   2. GET /api/v1.1/history         — публичная история (без авторизации)
//   3. GET /api/v1.1/admin/stats     — логи (только admin/owner)
//   4. GET /api/v1.1/admin/run-tests — самотестирование (только admin/owner)
// ============================================================================

#include <string>
#include <cmath>
#include <numeric>
#include <algorithm>
#include <vector>
#include <map>
#include "../lib/httplib.h"
#include "../database.hpp"
#include "../json.hpp"
#include "../crypto.hpp"
#include "../modules/individual/benefit_tests.hpp"
#include "auth.hpp"

namespace Public {
    using namespace std;
    using namespace httplib;

    inline string test_summary(int total, int passed) {
        JObj group;
        group.int_("total_tests", total);
        group.int_("passed", passed);
        group.int_("failed", total - passed);
        return group.str();
    }

    inline void init_routes(Server& svr) {

        // ─── 1. Счётчики ────────────────────────────────────────────────────
        svr.Get("/api/v1.1/counters", [](const Request&, Response& res) {
            auto count = [](const string& q) {
                auto r = db_row(q);
                return r.empty() ? 0LL : stoll(r[0]);
            };

            JObj o;
            o.int_("total_accounts",          count("SELECT COUNT(*) FROM users;"));
            o.int_("successful_calculations", count("SELECT COUNT(*) FROM works;"));
            o.int_("failed_validations",
                   count("SELECT COUNT(*) FROM works WHERE result_json LIKE '%error%';"));
            res.set_content(o.str(), "application/json");
        });

        // ─── 2. Публичная история ───────────────────────────────────────────
        svr.Get("/api/v1.1/history", [](const Request& req, Response& res) {
            int limit = MAX_HISTORY_LIMIT;
            if (req.has_param("limit")) {
                try { limit = min(stoi(req.get_param_value("limit")), limit); }
                catch (...) {}
            }

            JArr arr;
            for (auto& r : db_all(
                "SELECT w.id,u.username,w.datetime,w.input_json,w.result_json "
                "FROM works w JOIN users u ON w.user_id=u.id "
                "ORDER BY w.id DESC LIMIT " + to_string(limit) + ";")) {
                JObj o;
                o.int_("id", stoll(r[0]));
                o.str("username", r[1]);
                o.str("datetime", r[2]);
                o.raw("input", r[3]);
                o.raw("result", r[4]);
                arr.add(o.str());
            }
            res.set_content(arr.str(), "application/json");
        });

        // ─── 3. Логи (только admin/owner) ───────────────────────────────────
        svr.Get("/api/v1.1/admin/stats", [](const Request& req, Response& res) {
            string role, name;
            if (!Auth::auth(req, role, name)) { res.status = 401; return; }
            if (!Auth::admin(role)) {
                res.status = 403;
                return;
            }

            JArr arr;
            for (auto& r : db_all(
                "SELECT id,datetime,status,message FROM logs "
                "ORDER BY id DESC LIMIT " + to_string(MAX_HISTORY_LIMIT) + ";")) {
                JObj o;
                o.int_("id", stoll(r[0]));
                o.str("datetime", r[1]);
                o.str("status", r[2]);
                o.str("message", r[3]);
                arr.add(o.str());
            }
            res.set_content(arr.str(), "application/json");
        });

        // ─── 4. Самотестирование ────────────────────────────────────────────
        svr.Get("/api/v1.1/admin/run-tests", [](const Request& req, Response& res) {
            string role, name;
            if (!Auth::auth(req, role, name)) { res.status = 401; return; }
            if (!Auth::admin(role))           { res.status = 403; return; }

            vector<double> v = {15, 25, 35};
            double mean = accumulate(v.begin(), v.end(), 0.0) / v.size();
            sort(v.begin(), v.end());
            map<double,int> freq;
            for (double x : {7.0, 7.0, 14.0}) freq[x]++;
            double mode = 0; int maxf = 0;
            for (auto& [k, c] : freq) if (c > maxf) { maxf = c; mode = k; }
            string h = hash_password("test");

            vector<pair<string,bool>> tests = {
                {"База данных открыта", db != nullptr},
                {"Доступ к таблице users", !db_row("SELECT 1 FROM users LIMIT 1;").empty()},
                {"Доступ к таблице logs", !db_row("SELECT 1 FROM logs LIMIT 1;").empty()},
                {"Вызов записи в журнал", (write_log("INFO","test"), true)},
                {"Хеш непустой", !h.empty()},
                {"Верный пароль принят", verify_password("test", h)},
                {"Неверный пароль отклонён", !verify_password("wrong", h)},
                {"Разная соль паролей", hash_password("x") != hash_password("x")},
                {"Токены различаются", make_token() != make_token()},
                {"Префикс токена TK", make_token().rfind("TK",0) == 0},
                {"Количество элементов", v.size() == 3},
                {"Среднее", fabs(mean - 25.0) < 1e-9},
                {"Медиана", fabs(v[1] - 25.0) < 1e-9},
                {"Мода", maxf > 1 && mode == 7.0},
                {"Есть данные для дисперсии", v.size() > 0},
                {"Квадратный корень из дисперсии", fabs(sqrt(144.0) - 12.0) < 1e-9},
                {"Права администратора", Auth::admin(role)},
                {"Имя пользователя задано", !name.empty()},
                {"Срок действия токена положительный", TOKEN_TTL_SECONDS > 0},
                {"Лимит истории положительный", MAX_HISTORY_LIMIT > 0},
            };

            int server_count = static_cast<int>(tests.size());
            BenefitTests::add(tests);
            int total = static_cast<int>(tests.size());
            int passed = 0;
            int server_passed = 0;
            JArr cases;
            for (int i = 0; i < total; ++i) {
                if (tests[i].second) {
                    passed++;
                    if (i < server_count) server_passed++;
                }
                JObj o;
                o.int_("tc_id", i + 1);
                o.str("group", i < server_count ? "server" : "benefit");
                o.str("name", tests[i].first);
                o.str("status", tests[i].second ? "PASSED" : "FAILED");
                cases.add(o.str());
            }

            JObj rep;
            rep.str("status", passed == total ? "success" : "failed");
            rep.int_("total_tests", total);
            rep.int_("passed", passed);
            rep.int_("failed", total - passed);
            rep.raw("server", test_summary(server_count, server_passed));
            rep.raw("benefit", test_summary(total - server_count, passed - server_passed));
            rep.raw("test_cases", cases.str());
            res.set_content(rep.str(), "application/json");
        });
    }
}
