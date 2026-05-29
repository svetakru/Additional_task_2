#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <algorithm>
#include <climits>
#include <sstream>
#include <filesystem>

using namespace std;
namespace fs = std::filesystem;

// Структура для хранения информации о купюре
struct Bill {
    int denomination;
    int available;
    int used;
    Bill(int denom = 0, int avail = 0) : denomination(denom), available(avail), used(0) {}
};

// Парсинг кошелька из JSON строки
vector<pair<int, int>> parseWallet(const string& jsonStr) {
    vector<pair<int, int>> result;
    size_t walletPos = jsonStr.find("\"wallet\"");
    if (walletPos == string::npos) return result;
    size_t startArray = jsonStr.find('[', walletPos);
    if (startArray == string::npos) return result;
    size_t endArray = jsonStr.rfind(']');
    if (endArray == string::npos || endArray < startArray) return result;
    string arrayContent = jsonStr.substr(startArray + 1, endArray - startArray - 1);

    // Парсим каждую пару
    size_t pos = 0;

    while (pos < arrayContent.length()) {
        size_t pairStart = arrayContent.find('[', pos);
        if (pairStart == string::npos) break;
        size_t pairEnd = arrayContent.find(']', pairStart);
        if (pairEnd == string::npos) break;
        string pairStr = arrayContent.substr(pairStart + 1, pairEnd - pairStart - 1);
        pairStr.erase(remove_if(pairStr.begin(), pairStr.end(), ::isspace), pairStr.end());
        size_t comma = pairStr.find(',');
        if (comma != string::npos) {
            try {
                int denom = stoi(pairStr.substr(0, comma));
                int amount = stoi(pairStr.substr(comma + 1));
                result.push_back({ denom, amount });
            }
            catch (...) {}  // Игнорируем ошибки парсинга
        }
        pos = pairEnd + 1;
    }

    return result;
}

// Парсинг стратегии из JSON строки
string parseStrategy(const string& jsonStr) {
    size_t pos = jsonStr.find("\"strategy\"");
    if (pos == string::npos) return "";
    pos = jsonStr.find(':', pos);
    if (pos == string::npos) return "";
    pos = jsonStr.find('"', pos + 1);
    if (pos == string::npos) return "";
    size_t end = jsonStr.find('"', pos + 1);
    if (end == string::npos) return "";
    return jsonStr.substr(pos + 1, end - pos - 1);
}

// Парсинг суммы из JSON строки
int parseAmount(const string& jsonStr) {
    size_t pos = jsonStr.find("\"amount\"");
    if (pos == string::npos) return 0;
    pos = jsonStr.find(':', pos);
    if (pos == string::npos) return 0;
    pos++;

    while (pos < jsonStr.length() && (jsonStr[pos] == ' ' || jsonStr[pos] == '\t' || jsonStr[pos] == '\n' || jsonStr[pos] == '\r')) {
        pos++;
    }

    size_t end = pos;
    while (end < jsonStr.length() && (isdigit(jsonStr[end]))) {
        end++;
    }

    if (pos < end) {
        try {
            return stoi(jsonStr.substr(pos, end - pos));
        }
        catch (...) {
            return 0;
        }
    }

    return 0;
}

// Очистка JSON от лишних пробелов и переносов строк
string cleanJSON(const string& str) {
    string result;
    bool inString = false;

    for (char c : str) {
        if (c == '"') {
            inString = !inString;  // Переключаем флаг при кавычках
            result += c;
        }
        else if (inString) {
            result += c;  // Внутри строки сохраняем все символы
        }
        else if (!isspace(c)) {
            result += c;  // Вне строки удаляем пробелы
        }
    }

    return result;
}

// Формирование JSON строки результата
string saveResult(const vector<pair<int, int>>& dispense) {
    string result = "[\n{\n\"dispense\": [";

    for (size_t i = 0; i < dispense.size(); i++) {
        if (i > 0) result += ", ";
        result += "[" + to_string(dispense[i].first) + ", " + to_string(dispense[i].second) + "]";
    }

    result += "]\n}\n]";
    return result;
}

// Стратегия MAX - наибольшее количество купюр старшего номинала
bool findMaxStrategy(vector<Bill>& bills, int amount, vector<pair<int, int>>& result) {
    // Сортируем по убыванию номинала
    sort(bills.begin(), bills.end(), [](const Bill& a, const Bill& b) {
        return a.denomination > b.denomination;
        });
    int remaining = amount;

    // Жадно набираем сумму крупными купюрами
    for (auto& bill : bills) {
        int maxCanUse = min(bill.available, remaining / bill.denomination);
        bill.used = maxCanUse;
        remaining -= maxCanUse * bill.denomination;
        if (remaining == 0) break;
    }

    // Если остаток не ноль - решения нет
    if (remaining != 0) return false;

    // Формируем результат
    for (const auto& bill : bills) {
        if (bill.used > 0) {
            result.push_back({ bill.denomination, bill.used });
        }
    }

    // Сортируем результат по возрастанию номинала
    sort(result.begin(), result.end());
    return true;
}

// Глобальные переменные для MIN стратегии
vector<Bill> minBills;
int minBestCount;
vector<int> minBestUsed;
vector<int> minCurrentUsed;

// Рекурсивный поиск для MIN стратегии
void findMinDFS(int index, int remaining, int n, int totalCount) {
    if (remaining == 0) {
        if (totalCount > minBestCount) {
            minBestCount = totalCount;
            minBestUsed = minCurrentUsed;
        }
        return;
    }

    if (index >= n) return;

    int maxCount = min(minBills[index].available, remaining / minBills[index].denomination);

    for (int k = maxCount; k >= 0; k--) {
        minCurrentUsed[index] = k;
        findMinDFS(index + 1, remaining - k * minBills[index].denomination, n, totalCount + k);
        if (index == 0 && k == maxCount && minBestCount == totalCount + k) {
            break;
        }
    }

    minCurrentUsed[index] = 0;
}

// Стратегия MIN - наибольшее количество купюр младшего номинала
bool findMinStrategy(vector<Bill>& bills, int amount, vector<pair<int, int>>& result) {
    int n = bills.size();
    // Сортируем по возрастанию номинала
    sort(bills.begin(), bills.end(), [](const Bill& a, const Bill& b) {
        return a.denomination < b.denomination;
        });
    minBills = bills;
    minBestCount = -1;
    minBestUsed.assign(n, 0);
    minCurrentUsed.assign(n, 0);
    // Запускаем рекурсивный поиск
    findMinDFS(0, amount, n, 0);

    // Формируем результат
    if (minBestCount >= 0) {
        for (int i = 0; i < n; i++) {
            if (minBestUsed[i] > 0) {
                result.push_back({ minBills[i].denomination, minBestUsed[i] });
            }
        }
        return true;
    }

    return false;
}

// Глобальные переменные для UNIFORM стратегии
vector<Bill> uniformBills;
int uniformBestDiff;
vector<int> uniformBestUsed;
vector<int> uniformCurrentUsed;

// Рекурсивный поиск для UNIFORM стратегии
void findUniformDFS(int index, int remaining, int n) {
    if (remaining == 0) {
        int minCount = INT_MAX, maxCount = 0;
        for (int i = 0; i < n; i++) {
            minCount = min(minCount, uniformCurrentUsed[i]);
            maxCount = max(maxCount, uniformCurrentUsed[i]);
        }
        int diff = maxCount - minCount;

        if (diff < uniformBestDiff) {
            uniformBestDiff = diff;
            uniformBestUsed = uniformCurrentUsed;
        }
        return;
    }

    if (index >= n) return;

    int maxCount = min(uniformBills[index].available, remaining / uniformBills[index].denomination);

    for (int k = maxCount; k >= 0; k--) {
        uniformCurrentUsed[index] = k;
        findUniformDFS(index + 1, remaining - k * uniformBills[index].denomination, n);

        if (uniformBestDiff == 0) break;
    }

    uniformCurrentUsed[index] = 0;
}

// Стратегия UNIFORM - минимальная разница между максимальным и минимальным
bool findUniformStrategy(vector<Bill>& bills, int amount, vector<pair<int, int>>& result) {
    int n = bills.size();

    // Сортируем по возрастанию номинала
    sort(bills.begin(), bills.end(), [](const Bill& a, const Bill& b) {
        return a.denomination < b.denomination;
        });
    uniformBills = bills;
    uniformBestDiff = INT_MAX;
    uniformBestUsed.assign(n, 0);
    uniformCurrentUsed.assign(n, 0);
    // Запускаем рекурсивный поиск
    findUniformDFS(0, amount, n);

    // Формируем результат
    if (uniformBestDiff != INT_MAX) {
        for (int i = 0; i < n; i++) {
            if (uniformBestUsed[i] > 0) {
                result.push_back({ uniformBills[i].denomination, uniformBestUsed[i] });
            }
        }
        return true;
    }

    return false;
}


int main() {
    fs::path exePath = fs::current_path();
    fs::path projectPath = exePath;

    if (exePath.filename().string() == "Debug" || exePath.filename().string() == "Release") {
        projectPath = exePath.parent_path();
    }

    fs::path inputPath = projectPath / "input.json";   // Путь к входному файлу
    fs::path outputPath = projectPath / "output.json"; // Путь к выходному файлу

    // Открываем входной файл
    ifstream inputFile(inputPath);

    if (!inputFile.is_open()) {
        ofstream errorFile(outputPath);
        errorFile << "[\n{\n\"dispense\": []\n}\n]";
        errorFile.close();
        return 1;
    }

    // Читаем содержимое файла
    string jsonContent((istreambuf_iterator<char>(inputFile)), istreambuf_iterator<char>());
    inputFile.close();

    // Очищаем JSON от лишних пробелов
    string cleanedJson = cleanJSON(jsonContent);

    // Парсим входные данные
    vector<pair<int, int>> walletPairs = parseWallet(cleanedJson);
    int amount = parseAmount(cleanedJson);
    string strategy = parseStrategy(cleanedJson);

    // Преобразуем в вектор структур Bill
    vector<Bill> bills;
    for (const auto& pair : walletPairs) {
        bills.push_back(Bill(pair.first, pair.second));
    }

    // Выполняем выбранную стратегию
    vector<pair<int, int>> dispense;
    bool success = false;

    if (strategy == "MAX") {
        success = findMaxStrategy(bills, amount, dispense);
    }
    else if (strategy == "MIN") {
        success = findMinStrategy(bills, amount, dispense);
    }
    else if (strategy == "UNIFORM") {
        success = findUniformStrategy(bills, amount, dispense);
    }

    // Формируем JSON результат
    string resultJson;
    if (!success) {
        resultJson = "[\n{\n\"dispense\": []\n}\n]";
    }
    else {
        resultJson = saveResult(dispense);
    }

    // Записываем результат в выходной файл
    ofstream outputFile(outputPath);
    if (outputFile.is_open()) {
        outputFile << resultJson;
        outputFile.close();
    }

    return 0;
}