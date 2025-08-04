#include <iostream>
#include <bits/stdc++.h>

using namespace std;

#include "MySQLPool.h"
#include <iostream>

void testInsertAndQuery() {
    // 初始化连接池（只需调用一次）
    ConnectionPool::getInstance().init(
            "127.0.0.1",   // host
            3306,          // port
            "root",        // user
            "123456",    // password
            "testdb",     // dbname
            2,             // init size
            10             // max size
    );

    // 获取一个连接
    auto conn = ConnectionPool::getInstance().getConnection();
    if (!conn) {
        std::cerr << "Failed to get connection from pool.\n";
        return;
    }

    // 建表
    conn->execute("CREATE TABLE IF NOT EXISTS users (id INT AUTO_INCREMENT PRIMARY KEY, name VARCHAR(100), age INT)");

    // 插入数据
    conn->execute("INSERT INTO users(name, age) VALUES('Alice', 25)");
    conn->execute("INSERT INTO users(name, age) VALUES('Bob', 30)");

    std::cout << "Last Insert ID: " << conn->getLastInsertId() << "\n";

    // 查询一行
    auto oneRow = conn->queryOneRow("SELECT name, age FROM users WHERE name = 'Alice'");
    if (!oneRow.empty()) {
        std::cout << "Query One Row:\n";
        for (const auto& col : oneRow) {
            std::cout << col << " ";
        }
        std::cout << "\n";
    }

    // 查询多行
    auto allRows = conn->queryMultiRow("SELECT name, age FROM users");
    std::cout << "Query Multi Row:\n";
    for (const auto& row : allRows) {
        for (const auto& col : row) {
            std::cout << col << " ";
        }
        std::cout << "\n";
    }
}

void testTransaction() {
    auto conn = ConnectionPool::getInstance().getConnection();
    if (!conn) {
        std::cerr << "Failed to get connection from pool.\n";
        return;
    }

    conn->beginTransaction();
    conn->execute("INSERT INTO users(name, age) VALUES('Charlie', 22)");
    conn->execute("INSERT INTO users(name, age) VALUES('Diana', 28)");
    // conn->rollback(); // 可测试事务回滚
    conn->commit();      // 提交事务
}

int main() {
    testInsertAndQuery();
    testTransaction();
    return 0;
}

