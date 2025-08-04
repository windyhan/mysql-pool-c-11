//
// Created by han on 2025/8/4.
//


#ifndef MYSQL_CONNECTION_POOL_H
#define MYSQL_CONNECTION_POOL_H

#include <mysql/mysql.h>
#include <string>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <vector>
#include <map>

class MySQLConnection {
public:
    MySQLConnection(const std::string& host,
                    unsigned int port,
                    const std::string& user,
                    const std::string& password,
                    const std::string& dbname,
                    unsigned int timeout = 5);
    ~MySQLConnection();

    // 建立连接
    bool connect();

    // 关闭连接
    void close();

    // 是否有效（连接存活检测）
    bool isValid();

    // 执行 insert/update/delete 及其他非查询语句
    bool execute(const std::string& sql);

    // 执行 select 查询，返回结果集
    std::vector<std::vector<std::string>> queryMultiRow(const std::string& sql);

    // 执行 select 查询，返回一行记录
    std::vector<std::string> queryOneRow(const std::string& sql);

    // 事务接口
    bool beginTransaction();
    bool commit();
    bool rollback();

    // 获取最近一次插入的自增ID
    uint64_t getLastInsertId();

private:
    std::string host_;
    unsigned int port_;
    std::string user_;
    std::string password_;
    std::string dbname_;
    unsigned int timeout_;

    MYSQL* conn_;
    bool reconnect();

    // 禁止拷贝构造和赋值
    MySQLConnection(const MySQLConnection&) = delete;
    MySQLConnection& operator=(const MySQLConnection&) = delete;
};

class ConnectionPool {
public:
    // 获取单例实例
    static ConnectionPool& getInstance();

    // 初始化连接池
    void init(const std::string& host,
              unsigned int port,
              const std::string& user,
              const std::string& password,
              const std::string& dbname,
              size_t initSize = 5,
              size_t maxSize = 20,
              unsigned int timeout = 5);

    // 获取连接，带超时，返回 nullptr 表示失败
    std::shared_ptr<MySQLConnection> getConnection(unsigned int timeoutSec = 3);

    // 关闭连接池，释放所有连接
    void closePool();

private:
    ConnectionPool();
    ~ConnectionPool();

    void addConnection(size_t count);
    void destroyConnection(MySQLConnection* conn);

    // 禁止拷贝构造和赋值
    ConnectionPool(const ConnectionPool&) = delete;
    ConnectionPool& operator=(const ConnectionPool&) = delete;

private:
    std::string host_;
    unsigned int port_;
    std::string user_;
    std::string password_;
    std::string dbname_;
    unsigned int timeout_;

    size_t maxSize_;
    size_t initSize_;
    size_t currentSize_;

    std::queue<MySQLConnection*> idleQueue_;
    std::mutex mutex_;
    std::condition_variable cond_;
};

#endif // MYSQL_CONNECTION_POOL_H


