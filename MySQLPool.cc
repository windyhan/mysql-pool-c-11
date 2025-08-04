//
// Created by han on 2025/8/4.
//

#include "MySQLPool.h"
#include <iostream>
#include <chrono>

// 构造函数，初始化
MySQLConnection::MySQLConnection(const std::string& host,
                                 unsigned int port,
                                 const std::string& user,
                                 const std::string& password,
                                 const std::string& dbname,
                                 unsigned int timeout)
        : host_(host),
          port_(port),
          user_(user),
          password_(password),
          dbname_(dbname),
          timeout_(timeout),
          conn_(nullptr) {
}


// 析构函数，关闭连接释放资源
MySQLConnection::~MySQLConnection() {
    if (conn_) {
        mysql_close(conn_);
        conn_ = nullptr;
    }
}

// 连接数据库
bool MySQLConnection::connect() {
    if (conn_) {
        mysql_close(conn_);
        conn_ = nullptr;
    }
    conn_ = mysql_init(nullptr);
    if (!conn_) return false;

    mysql_options(conn_, MYSQL_OPT_CONNECT_TIMEOUT, &timeout_);
    MYSQL* ret = mysql_real_connect(conn_, host_.c_str(), user_.c_str(),
                                    password_.c_str(), dbname_.c_str(),
                                    port_, nullptr, 0);
    if (!ret) {
        mysql_close(conn_);
        conn_ = nullptr;
        return false;
    }
    return true;
}

//  重连，内部调用
bool MySQLConnection::reconnect() {
    return connect();
}


// 关闭连接
void MySQLConnection::close() {
    if (conn_) {
        mysql_close(conn_);
        conn_ = nullptr;
    }
}

// 判断连接是否有效（ping测试）
bool MySQLConnection::isValid() {
    if (!conn_) return false;
    // mysql_ping 会尝试重新连接失效的连接
    if (mysql_ping(conn_) != 0) {
        return false;
    }
    return true;
}


// 执行非查询语句（insert/update/delete）
bool MySQLConnection::execute(const std::string& sql) {
    if (!conn_) {
        std::cerr << "Connection not initialized\n";
        return false;
    }
    if (mysql_query(conn_, sql.c_str()) != 0) {
        std::cerr << "mysql_query error: " << mysql_error(conn_) << "\n";
        return false;
    }
    return true;
}

// 执行查询语句，返回结果集
std::vector<std::vector<std::string>> MySQLConnection::queryMultiRow(const std::string& sql) {
    std::vector<std::vector<std::string>> results;

    if (!conn_) {
        std::cerr << "Connection not initialized\n";
        return results;
    }

    if (mysql_query(conn_, sql.c_str()) != 0) {
        std::cerr << "mysql_query error: " << mysql_error(conn_) << "\n";
        return results;
    }

    MYSQL_RES* res = mysql_store_result(conn_);
    if (!res) {
        std::cerr << "mysql_store_result error: " << mysql_error(conn_) << "\n";
        return results;
    }

    int num_fields = mysql_num_fields(res);
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res)) != nullptr) {
        unsigned long* lengths = mysql_fetch_lengths(res);
        std::vector<std::string> rowVec;
        for (int i = 0; i < num_fields; ++i) {
            if (row[i]) {
                rowVec.emplace_back(row[i], lengths[i]);
            } else {
                rowVec.emplace_back("NULL");
            }
        }
        results.emplace_back(std::move(rowVec));
    }

    mysql_free_result(res);
    return results;
}


std::vector<std::string> MySQLConnection::queryOneRow(const std::string& sql) {
    std::vector<std::string> result;

    if (!conn_) {
        std::cerr << "Connection not initialized\n";
        return result;
    }

    if (mysql_query(conn_, sql.c_str()) != 0) {
        std::cerr << "mysql_query error: " << mysql_error(conn_) << "\n";
        return result;
    }

    MYSQL_RES* res = mysql_store_result(conn_);
    if (!res) {
        std::cerr << "mysql_store_result error: " << mysql_error(conn_) << "\n";
        return result;
    }

    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) {
        unsigned long* lengths = mysql_fetch_lengths(res);
        int num_fields = mysql_num_fields(res);
        for (int i = 0; i < num_fields; ++i) {
            if (row[i]) {
                result.emplace_back(row[i], lengths[i]);
            } else {
                result.emplace_back("NULL");
            }
        }
    }

    mysql_free_result(res);
    return result;
}


// 事务相关接口
bool MySQLConnection::beginTransaction() {
    return execute("START TRANSACTION");
}

bool MySQLConnection::commit() {
    return execute("COMMIT");
}

bool MySQLConnection::rollback() {
    return execute("ROLLBACK");
}

// 获取最近一次插入的自增ID
uint64_t MySQLConnection::getLastInsertId() {
    if (!conn_) return 0;
    return mysql_insert_id(conn_);
}













// 单例模式，局部静态变量线程安全
ConnectionPool& ConnectionPool::getInstance() {
    static ConnectionPool instance;
    return instance;
}

ConnectionPool::ConnectionPool()
        : port_(0), timeout_(5), maxSize_(20), initSize_(5), currentSize_(0) {}

ConnectionPool::~ConnectionPool() {
    closePool();
}

void ConnectionPool::init(const std::string& host,
                          unsigned int port,
                          const std::string& user,
                          const std::string& password,
                          const std::string& dbname,
                          size_t initSize,
                          size_t maxSize,
                          unsigned int timeout) {
    host_ = host;
    port_ = port;
    user_ = user;
    password_ = password;
    dbname_ = dbname;
    timeout_ = timeout;
    initSize_ = initSize;
    maxSize_ = maxSize;

    std::lock_guard<std::mutex> lock(mutex_);
    addConnection(initSize_);
}

// 添加 count 条连接到空闲队列
void ConnectionPool::addConnection(size_t count) {
    for (size_t i = 0; i < count; ++i) {
        MySQLConnection* conn = new MySQLConnection(host_, port_, user_, password_, dbname_, timeout_);
        if (conn->connect()) {
            idleQueue_.push(conn);
            ++currentSize_;
        } else {
            std::cerr << "Failed to create connection #" << i << "\n";
            delete conn;
        }
    }
}

// 销毁单个连接
void ConnectionPool::destroyConnection(MySQLConnection* conn) {
    if (conn) {
        conn->close();
        delete conn;
    }
}

// 关闭连接池，释放所有空闲连接
void ConnectionPool::closePool() {
    std::lock_guard<std::mutex> lock(mutex_);
    while (!idleQueue_.empty()) {
        MySQLConnection* conn = idleQueue_.front();
        idleQueue_.pop();
        destroyConnection(conn);
        --currentSize_;
    }
}

// 获取连接，带超时，返回 nullptr 表示失败
std::shared_ptr<MySQLConnection> ConnectionPool::getConnection(unsigned int timeoutSec) {
    std::unique_lock<std::mutex> lock(mutex_);

    auto waitUntil = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSec);

    while (idleQueue_.empty()) {
        // 如果当前连接数小于最大，尝试创建新连接
        if (currentSize_ < maxSize_) {
            addConnection(1);
            break;  // 新连接放入idleQueue，退出等待
        }
        // 等待直到超时或者有连接归还
        if (cond_.wait_until(lock, waitUntil) == std::cv_status::timeout) {
            // 超时仍无连接
            return nullptr;
        }
    }

    if (idleQueue_.empty()) {
        // 超时或没连接可用
        return nullptr;
    }

    // 从队列取出连接
    MySQLConnection* conn = idleQueue_.front();
    idleQueue_.pop();

    // 使用 shared_ptr 管理，析构时归还连接池
    std::shared_ptr<MySQLConnection> connPtr(
            conn,
            [this](MySQLConnection* p) {
                // 连接归还池中
                std::lock_guard<std::mutex> lock(this->mutex_);
                this->idleQueue_.push(p);
                this->cond_.notify_one();
            });

    return connPtr;
}