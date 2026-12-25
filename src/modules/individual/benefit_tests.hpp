#pragma once
#include "variant_mine.hpp"
#include <string>
#include <utility>
#include <vector>

namespace BenefitTests {
    using namespace std;

    // Проверяем весь путь от строки запроса до строки ответа.
    inline bool check(const string& body, const string& expected) {
        auto in = TaskVariant::parse(body);
        if (!TaskVariant::validate(in).empty()) return false;
        auto out = TaskVariant::calculate(in);
        return TaskVariant::to_json(out) == expected;
    }

    // Ошибочный запрос не должен попасть на расчёт.
    inline bool rejected(const string& body) {
        auto in = TaskVariant::parse(body);
        return !TaskVariant::validate(in).empty();
    }

    inline void add(vector<pair<string, bool>>& tests) {
        // Суммы в ответе указаны в копейках.
        tests.push_back({"Нет статуса безработного", check(
            R"({"mode":1,"recognized":0})",
            R"({"months":0,"payments_kop":[],"total_kop":0})")});
        tests.push_back({"Ноль недель работы", check(
            R"({"mode":1,"recognized":1,"weeks":0})",
            R"({"months":3,"payments_kop":[186300,186300,186300],"total_kop":558900})")});
        tests.push_back({"25 недель, заработок не требуется", check(
            R"({"mode":1,"recognized":1,"weeks":25})",
            R"({"months":3,"payments_kop":[186300,186300,186300],"total_kop":558900})")});
        tests.push_back({"26 недель, заработок 10 000 рублей", check(
            R"({"mode":1,"recognized":1,"weeks":26,"salary_rub":10000})",
            R"({"months":6,"payments_kop":[750000,750000,750000,600000,600000,600000],)"
            R"("total_kop":4050000})")});
        tests.push_back({"Минимум в обоих периодах", check(
            R"({"mode":1,"recognized":1,"weeks":26,"salary_rub":1})",
            R"({"months":6,"payments_kop":[186300,186300,186300,186300,186300,186300],)"
            R"("total_kop":1117800})")});
        tests.push_back({"Ограничение только с четвёртого месяца", check(
            R"({"mode":1,"recognized":1,"weeks":26,"salary_rub":12000})",
            R"({"months":6,"payments_kop":[900000,900000,900000,620900,620900,620900],)"
            R"("total_kop":4562700})")});
        tests.push_back({"Верхние границы недель и заработка", check(
            R"({"mode":1,"recognized":1,"weeks":52,"salary_rub":1000000000})",
            R"({"months":6,"payments_kop":[1588600,1588600,1588600,620900,620900,620900],)"
            R"("total_kop":6628500})")});
        tests.push_back({"Выплаты с копейками", check(
            R"({"mode":1,"recognized":1,"weeks":26,"salary_rub":7401})",
            R"({"months":6,"payments_kop":[555075,555075,555075,444060,444060,444060],)"
            R"("total_kop":2997405})")});

        tests.push_back({"Подбор для нижней границы", check(
            R"({"mode":2,"target_rub":1863})",
            R"({"salary_rub":1,"first_kop":186300})")});
        tests.push_back({"Подбор для пособия 2 000 рублей", check(
            R"({"mode":2,"target_rub":2000})",
            R"({"salary_rub":2667,"first_kop":200025})")});
        tests.push_back({"Подбор для верхней границы", check(
            R"({"mode":2,"target_rub":15886})",
            R"({"salary_rub":21182,"first_kop":1588600})")});

        tests.push_back({"Нет режима", rejected(R"({})")});
        tests.push_back({"Нет числа недель", rejected(
            R"({"mode":1,"recognized":1})")});
        tests.push_back({"Нет заработка при 26 неделях", rejected(
            R"({"mode":1,"recognized":1,"weeks":26})")});
        tests.push_back({"53 недели за год", rejected(
            R"({"mode":1,"recognized":1,"weeks":53,"salary_rub":10000})")});
        tests.push_back({"Цель выше максимума", rejected(
            R"({"mode":2,"target_rub":15887})")});
        tests.push_back({"Дробное число недель", rejected(
            R"({"mode":1,"recognized":1,"weeks":15.5})")});
        tests.push_back({"Лишнее поле", rejected(
            R"({"mode":2,"target_rub":2000,"extra":1})")});
        tests.push_back({"Повтор поля", rejected(
            R"({"mode":2,"target_rub":2000,"target_rub":3000})")});
        tests.push_back({"Нет закрывающей скобки", rejected(
            R"({"mode":2,"target_rub":2000)")});
    }
}
