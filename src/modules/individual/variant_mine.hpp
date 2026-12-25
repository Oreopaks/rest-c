#pragma once

#include <string>
#include "../../json.hpp"

namespace TaskVariant {

const int min_benefit = 1863;
const int max_first = 15886;
const int max_second = 6209;
const int min_weeks = 26;

struct Input {
    // В запросе допустимы только неотрицательные числа. -1 означает пропуск.
    int mode = -1;
    int recognized = -1;
    int weeks = -1;
    int salary_rub = -1;
    int target_rub = -1;
    bool valid_json = false;
};

struct Output {
    int mode = 0;
    int months = 0;
    long long payments_kop[6] = {};
    long long total_kop = 0;
    int salary_rub = 0;
    long long first_kop = 0;
};

inline void skip_spaces(const std::string& body, size_t& i) {
    while (i < body.size() && (body[i] == ' ' || body[i] == '\t' ||
           body[i] == '\n' || body[i] == '\r')) {
        i++;
    }
}

// Разбираем только наш формат: объект с целыми числами, без вложений.
inline Input parse(const std::string& body) {
    Input in;
    size_t i = 0;
    skip_spaces(body, i);
    if (body[i] != '{') return in;
    i++;
    skip_spaces(body, i);

    while (body[i] != '}') {
        if (body[i] != '"') return in;
        i++;
        size_t start = i;
        while (i < body.size() && body[i] != '"') i++;
        if (i == body.size()) return in;
        std::string key = body.substr(start, i - start);
        i++;
        skip_spaces(body, i);
        if (body[i] != ':') return in;
        i++;
        skip_spaces(body, i);

        if (body[i] < '0' || body[i] > '9') return in;
        start = i;
        long long number = 0;
        while (body[i] >= '0' && body[i] <= '9') {
            number = number * 10 + (body[i] - '0');
            if (number > 1000000000) return in;
            i++;
        }
        if (body[start] == '0' && i - start > 1) return in;

        int value = static_cast<int>(number);
        if (key == "mode" && in.mode == -1) in.mode = value;
        else if (key == "recognized" && in.recognized == -1) in.recognized = value;
        else if (key == "weeks" && in.weeks == -1) in.weeks = value;
        else if (key == "salary_rub" && in.salary_rub == -1) in.salary_rub = value;
        else if (key == "target_rub" && in.target_rub == -1) in.target_rub = value;
        else return in;  // Неизвестное поле или повтор.

        skip_spaces(body, i);
        if (body[i] == '}') break;
        if (body[i] != ',') return in;
        i++;
        skip_spaces(body, i);
        if (body[i] == '}') return in;
    }

    i++;
    skip_spaces(body, i);
    in.valid_json = (i == body.size());
    return in;
}

inline std::string validate(const Input& in) {
    if (!in.valid_json)
        return "Проверьте JSON, имена полей и целые числа от 0 до 1000000000";
    if (in.mode == 2) {
        if (in.recognized != -1 || in.weeks != -1 || in.salary_rub != -1)
            return "Для подбора нужны только mode и target_rub";
        if (in.target_rub < min_benefit || in.target_rub > max_first)
            return "Укажите target_rub от 1863 до 15886 рублей";
        return "";
    }

    if (in.mode != 1) return "Укажите mode: 1 или 2";
    if (in.target_rub != -1) return "Для прямого расчёта уберите target_rub";
    if (in.recognized != 0 && in.recognized != 1)
        return "Укажите recognized: 0 или 1";
    if (in.recognized == 0) {
        if (in.weeks != -1 || in.salary_rub != -1)
            return "При recognized = 0 уберите weeks и salary_rub";
        return "";
    }
    if (in.weeks < 0 || in.weeks > 52)
        return "Укажите weeks от 0 до 52";
    if (in.weeks < min_weeks) {
        if (in.salary_rub != -1) return "При стаже до 26 недель уберите salary_rub";
    } else if (in.salary_rub < 1 || in.salary_rub > 1000000000) {
        return "Укажите salary_rub от 1 до 1000000000 рублей";
    }
    return "";
}

inline long long monthly_benefit(int weeks, int salary, int month) {
    if (weeks < min_weeks) return min_benefit * 100;

    int percent = 75;
    int maximum = max_first;
    if (month > 3) {
        percent = 60;
        maximum = max_second;
    }

    // 75 % от рубля составляют 75 копеек.
    long long amount = salary;
    amount = amount * percent;
    if (amount < min_benefit * 100) return min_benefit * 100;
    if (amount > maximum * 100) return maximum * 100;
    return amount;
}

inline Output direct_calculation(const Input& in) {
    Output out;
    out.mode = 1;
    if (in.recognized == 1) {
        out.months = 3;
        if (in.weeks >= min_weeks) out.months = 6;
    }

    for (int month = 1; month <= out.months; month++) {
        long long amount = monthly_benefit(in.weeks, in.salary_rub, month);
        out.payments_kop[month - 1] = amount;
        out.total_kop += amount;
    }
    return out;
}

inline Output reverse_calculation(const Input& in) {
    Output out;
    out.mode = 2;
    int salary = 1;
    while (monthly_benefit(min_weeks, salary, 1) < in.target_rub * 100) {
        salary++;
    }
    out.salary_rub = salary;
    out.first_kop = monthly_benefit(min_weeks, salary, 1);
    return out;
}

inline Output calculate(const Input& in) {
    if (in.mode == 1) return direct_calculation(in);
    return reverse_calculation(in);
}

inline std::string to_json(const Output& out) {
    JObj result;
    if (out.mode == 1) {
        JArr payments;
        for (int i = 0; i < out.months; i++) {
            payments.add(std::to_string(out.payments_kop[i]));
        }
        result.int_("months", out.months);
        result.raw("payments_kop", payments.str());
        result.int_("total_kop", out.total_kop);
    } else {
        result.int_("salary_rub", out.salary_rub);
        result.int_("first_kop", out.first_kop);
    }
    return result.str();
}

} // namespace TaskVariant
