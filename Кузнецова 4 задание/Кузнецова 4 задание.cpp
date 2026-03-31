#include <iostream>
#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <string>
#include <regex>
#include <fstream>
#include <iomanip>

using namespace std;

// ==========================================
// БЛОК 1: УТИЛИТЫ И СТРОГАЯ ВАЛИДАЦИЯ (REGEX)
// ==========================================

void setColor(int color) {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), color);
}

// Валидация Email (std::regex)
string getValidEmail() {
    regex pattern(R"([a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\.[a-zA-Z]{2,})");
    string email;
    while (true) {
        cin >> email;
        if (regex_match(email, pattern)) return email;
        setColor(12); cout << "Неверный формат Email! Повторите: "; setColor(7);
    }
}

// Валидация имени (только буквы, std::regex)
string getValidName() {
    regex pattern(R"(^[a-zA-Zа-яА-ЯёЁ]+$)");
    string name;
    while (true) {
        cin >> name;
        if (regex_match(name, pattern)) return name;
        setColor(12); cout << "Имя должно содержать только буквы! Повторите: "; setColor(7);
    }
}

// Валидация числа (std::regex)
int getValidInt() {
    regex pattern(R"(^\d+$)");
    string num;
    while (true) {
        cin >> num;
        if (regex_match(num, pattern)) return stoi(num);
        setColor(12); cout << "Ожидается целое число! Повторите: "; setColor(7);
    }
}

// ==========================================
// БЛОК 2: ОСНОВНЫЕ ТРЕБОВАНИЯ (ГРУППА 3 И 4)
// ==========================================

// ТРЕБОВАНИЕ: Фильтрация по 3-м параметрам (Год поступления, Часть фамилии, Статус отчисления)
void complexFilter(SQLHDBC hDbc) {
    cout << "\n--- СЛОЖНЫЙ ФИЛЬТР СТУДЕНТОВ ---" << endl;
    cout << "Введите год поступления: ";
    SQLINTEGER year = getValidInt();

    cout << "Введите часть фамилии: ";
    string lastNameMask; cin >> lastNameMask;
    lastNameMask = "%" + lastNameMask + "%";

    SQLINTEGER isExpelled = 0; // Ищем только активных

    SQLHSTMT hStmt;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &hStmt);

    // Запрос с JOIN'ами
    string query = "SELECT s.FirstName, s.LastName, g.Name, s.Email "
        "FROM Students s "
        "JOIN Groups g ON s.GroupID = g.GroupID "
        "WHERE g.EnrollmentYear = ? AND s.LastName LIKE ? AND s.IsExpelled = ?";

    SQLPrepareA(hStmt, (SQLCHAR*)query.c_str(), SQL_NTS);

    // СТРОГО SQLBindParameter
    SQLBindParameter(hStmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &year, 0, NULL);
    SQLBindParameter(hStmt, 2, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR, 50, 0, (SQLPOINTER)lastNameMask.c_str(), 0, NULL);
    SQLBindParameter(hStmt, 3, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_BIT, 0, 0, &isExpelled, 0, NULL);

    SQLExecute(hStmt);

    cout << "\nРезультаты фильтрации:" << endl;
    cout << left << setw(15) << "Имя" << setw(15) << "Фамилия" << setw(10) << "Группа" << "Email" << endl;
    cout << string(60, '-') << endl;

    char fName[50], lName[50], gName[50], email[100];
    while (SQLFetch(hStmt) == SQL_SUCCESS) {
        SQLGetData(hStmt, 1, SQL_C_CHAR, fName, 50, NULL);
        SQLGetData(hStmt, 2, SQL_C_CHAR, lName, 50, NULL);
        SQLGetData(hStmt, 3, SQL_C_CHAR, gName, 50, NULL);
        SQLGetData(hStmt, 4, SQL_C_CHAR, email, 100, NULL);
        cout << left << setw(15) << fName << setw(15) << lName << setw(10) << gName << email << endl;
    }
    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    system("pause");
}

// ТРЕБОВАНИЕ: Интеграция с ФС (Экспорт в CSV)
void exportStudentsToCSV(SQLHDBC hDbc) {
    ofstream file("StudentsReport.csv");
    if (!file.is_open()) {
        cout << "Ошибка создания файла!" << endl; return;
    }
    file << "ID;FirstName;LastName;Email\n";

    SQLHSTMT hStmt;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &hStmt);
    SQLExecDirectA(hStmt, (SQLCHAR*)"SELECT StudentID, FirstName, LastName, Email FROM Students", SQL_NTS);

    SQLINTEGER id; char fName[50], lName[50], email[100];
    int count = 0;
    while (SQLFetch(hStmt) == SQL_SUCCESS) {
        SQLGetData(hStmt, 1, SQL_C_SLONG, &id, 0, NULL);
        SQLGetData(hStmt, 2, SQL_C_CHAR, fName, 50, NULL);
        SQLGetData(hStmt, 3, SQL_C_CHAR, lName, 50, NULL);
        SQLGetData(hStmt, 4, SQL_C_CHAR, email, 100, NULL);
        file << id << ";" << fName << ";" << lName << ";" << email << "\n";
        count++;
    }
    file.close();
    setColor(10); cout << "Успешно экспортировано " << count << " записей в StudentsReport.csv" << endl; setColor(7);
    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    system("pause");
}

// ==========================================
// БЛОК 3: 5 ДОПОЛНИТЕЛЬНЫХ ФУНКЦИЙ 
// ==========================================

// ДОП. ФУНКЦИЯ 1: Мягкое отчисление студента (Soft Delete).
// Обоснование: В ВУЗе нельзя физически удалять студентов (нарушит FK в Оценках). Нужно менять статус.
void softExpelStudent(SQLHDBC hDbc) {
    cout << "Введите ID студента для отчисления: ";
    SQLINTEGER id = getValidInt();

    SQLHSTMT hStmt;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &hStmt);
    string query = "UPDATE Students SET IsExpelled = 1 WHERE StudentID = ?";
    SQLPrepareA(hStmt, (SQLCHAR*)query.c_str(), SQL_NTS);
    SQLBindParameter(hStmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    if (SQLExecute(hStmt) == SQL_SUCCESS) {
        setColor(10); cout << "Студент переведен в статус 'Отчислен'." << endl; setColor(7);
    }
    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    system("pause");
}

// ДОП. ФУНКЦИЯ 2: Добавление нового студента (CRUD с полной валидацией)
// Обоснование: Базовая потребность экосистемы ВУЗа для ведения картотеки.
void addStudent(SQLHDBC hDbc) {
    cout << "Введите Имя: "; string fname = getValidName();
    cout << "Введите Фамилию: "; string lname = getValidName();
    cout << "Введите дату рождения (YYYY-MM-DD): "; string dob; cin >> dob; // Можно усложнить regex для даты
    cout << "Введите Email: "; string email = getValidEmail();
    cout << "Введите ID группы: "; SQLINTEGER groupID = getValidInt();

    SQLHSTMT hStmt;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &hStmt);
    string query = "INSERT INTO Students (FirstName, LastName, DateOfBirth, Email, GroupID) VALUES (?, ?, ?, ?, ?)";
    SQLPrepareA(hStmt, (SQLCHAR*)query.c_str(), SQL_NTS);

    SQLBindParameter(hStmt, 1, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR, 50, 0, (SQLPOINTER)fname.c_str(), 0, NULL);
    SQLBindParameter(hStmt, 2, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR, 50, 0, (SQLPOINTER)lname.c_str(), 0, NULL);
    SQLBindParameter(hStmt, 3, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR, 20, 0, (SQLPOINTER)dob.c_str(), 0, NULL);
    SQLBindParameter(hStmt, 4, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR, 100, 0, (SQLPOINTER)email.c_str(), 0, NULL);
    SQLBindParameter(hStmt, 5, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &groupID, 0, NULL);

    if (SQLExecute(hStmt) == SQL_SUCCESS) {
        setColor(10); cout << "Студент успешно зачислен!" << endl; setColor(7);
    }
    else {
        setColor(12); cout << "Ошибка при добавлении (возможно неверный ID группы или email занят)." << endl; setColor(7);
    }
    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    system("pause");
}

// ДОП. ФУНКЦИЯ 3: Поиск свободных аудиторий от N мест
// Обоснование: Управление ресурсами ВУЗа. Менеджеру нужно знать, куда посадить поток.
void findLargeClassrooms(SQLHDBC hDbc) {
    cout << "Минимальная вместимость аудитории: ";
    SQLINTEGER minCapacity = getValidInt();

    SQLHSTMT hStmt;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &hStmt);
    string query = "SELECT Number, Capacity FROM Classrooms WHERE Capacity >= ?";
    SQLPrepareA(hStmt, (SQLCHAR*)query.c_str(), SQL_NTS);
    SQLBindParameter(hStmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &minCapacity, 0, NULL);

    SQLExecute(hStmt);
    char num[20]; SQLINTEGER cap;
    cout << "\nПодходящие аудитории:\n";
    while (SQLFetch(hStmt) == SQL_SUCCESS) {
        SQLGetData(hStmt, 1, SQL_C_CHAR, num, 20, NULL);
        SQLGetData(hStmt, 2, SQL_C_SLONG, &cap, 0, NULL);
        cout << "Аудитория " << num << " (Мест: " << cap << ")" << endl;
    }
    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    system("pause");
}

// ДОП. ФУНКЦИЯ 4: Вывод среднего балла университета (Агрегация)
// Обоснование: Оценка общей успеваемости студентов для ректората.
void showAverageUniversityScore(SQLHDBC hDbc) {
    SQLHSTMT hStmt;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &hStmt);
    SQLExecDirectA(hStmt, (SQLCHAR*)"SELECT AVG(Score), COUNT(*) FROM Grades", SQL_NTS);

    SQLINTEGER avgScore, count;
    if (SQLFetch(hStmt) == SQL_SUCCESS) {
        SQLGetData(hStmt, 1, SQL_C_SLONG, &avgScore, 0, NULL);
        SQLGetData(hStmt, 2, SQL_C_SLONG, &count, 0, NULL);
        cout << "\n=== СТАТИСТИКА УСПЕВАЕМОСТИ ===" << endl;
        cout << "Всего оценок в базе: " << count << endl;
        cout << "Средний балл по университету: " << avgScore << "/100" << endl;
    }
    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    system("pause");
}

// ДОП. ФУНКЦИЯ 5: Запись локального лога (Аудит)
// Обоснование: Требование безопасности. Фиксация входа в систему.
void writeAuditLog() {
    ofstream log("SystemLog.txt", ios::app);
    if (log.is_open()) {
        log << "Система запущена. Выполнен вход в базу данных.\n";
        log.close();
    }
}

// ==========================================
// БЛОК 4: ОСНОВНОЙ ЦИКЛ (МЕНЮ)
// ==========================================

int main() {
    setlocale(LC_ALL, "Russian");
    SetConsoleCP(1251); SetConsoleOutputCP(1251);

    SQLHENV hEnv; SQLHDBC hDbc;
    SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &hEnv);
    SQLSetEnvAttr(hEnv, SQL_ATTR_ODBC_VERSION, (void*)SQL_OV_ODBC3, 0);
    SQLAllocHandle(SQL_HANDLE_DBC, hEnv, &hDbc);

    string connStr = "Driver={ODBC Driver 17 for SQL Server};Server=.\\SQLEXPRESS;Database=UniversityDB;Trusted_Connection=yes;";
    if (!SQL_SUCCEEDED(SQLDriverConnectA(hDbc, NULL, (SQLCHAR*)connStr.c_str(), SQL_NTS, NULL, 0, NULL, SQL_DRIVER_NOPROMPT))) {
        setColor(12); cout << "Ошибка подключения к БД UniversityDB!" << endl; return -1;
    }

    writeAuditLog(); // Вызов доп функции 5

    int choice;
    do {
        system("cls");
        cout << "=== ИНФОРМАЦИОННАЯ СИСТЕМА УНИВЕРСИТЕТА ===" << endl;
        cout << "1. Добавить студента (Regex + Parametrized SQL)" << endl;
        cout << "2. Сложный фильтр студентов (JOIN + 3 параметра)" << endl;
        cout << "3. Отчислить студента (Soft Delete)" << endl;
        cout << "4. Найти свободные аудитории" << endl;
        cout << "5. Статистика успеваемости (AVG)" << endl;
        cout << "6. Экспорт списка студентов в CSV" << endl;
        cout << "0. Выход" << endl;
        cout << "Выберите действие: ";
        choice = getValidInt();

        switch (choice) {
        case 1: addStudent(hDbc); break;
        case 2: complexFilter(hDbc); break;
        case 3: softExpelStudent(hDbc); break;
        case 4: findLargeClassrooms(hDbc); break;
        case 5: showAverageUniversityScore(hDbc); break;
        case 6: exportStudentsToCSV(hDbc); break;
        }
    } while (choice != 0);

    SQLDisconnect(hDbc);
    SQLFreeHandle(SQL_HANDLE_DBC, hDbc);
    SQLFreeHandle(SQL_HANDLE_ENV, hEnv);
    return 0;
}
void viewStudentsSorted(SQLHDBC hDbc) {
    cout << "Выберите поле для сортировки:\n";
    cout << "1. По фамилии (А-Я)\n";
    cout << "2. По году поступления (сначала новые)\n";
    cout << "3. По ID (по умолчанию)\n";

    int choice;
    cin >> choice;

    // Базовая часть запроса
    string query = "SELECT s.FirstName, s.LastName, g.EnrollmentYear "
        "FROM Students s JOIN Groups g ON s.GroupID = g.GroupID ";

    // Добавляем сортировку в зависимости от выбора пользователя
    switch (choice) {
    case 1: query += "ORDER BY s.LastName ASC"; break;
    case 2: query += "ORDER BY g.EnrollmentYear DESC"; break;
    case 3: query += "ORDER BY s.StudentID ASC"; break;
    default: query += "ORDER BY s.StudentID ASC"; break;
    }

    SQLHSTMT hStmt;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &hStmt);

    // Выполняем сформированный запрос
    SQLExecDirectA(hStmt, (SQLCHAR*)query.c_str(), SQL_NTS);

    // Вывод с соблюдением форматирования (обрезка до 15 символов)
    char fName[50], lName[50];
    int year;

    cout << "\n" << left << setw(18) << "Имя" << setw(18) << "Фамилия" << "Год" << endl;
    cout << string(45, '-') << endl;

    while (SQLFetch(hStmt) == SQL_SUCCESS) {
        SQLGetData(hStmt, 1, SQL_C_CHAR, fName, 50, NULL);
        SQLGetData(hStmt, 2, SQL_C_CHAR, lName, 50, NULL);
        SQLGetData(hStmt, 3, SQL_C_SLONG, &year, 0, NULL);

        string sName = lName;
        // Правило 15 символов: если длиннее, обрезаем и ставим троеточие
        if (sName.length() > 15) {
            sName = sName.substr(0, 12) + "...";
        }

        cout << left << setw(18) << fName << setw(18) << sName << year << endl;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    system("pause");
}