#include <string>
#include <iostream>
#include <thread>
#include <chrono>
#include <muduo/net/TcpServer.h>
#include <muduo/base/Logging.h>
#include <muduo/net/EventLoop.h>

#include"../include/ChatServer.h"

// RabbitMQ 消费配置：用于异步执行 SQL。
const std::string RABBITMQ_HOST = "localhost";
const std::string QUEUE_NAME = "sql_queue";
const int THREAD_NUM = 2;

// RabbitMQ 工作线程回调：
// 每消费到一条 SQL 语句，就执行一次数据库更新。
void executeMysql(const std::string sql) {
    http::MysqlUtil mysqlUtil_;
    mysqlUtil_.executeUpdate(sql);
}


int main(int argc, char* argv[]) {
    // 打印当前进程 ID，便于排查问题或部署时定位进程。
	LOG_INFO << "pid = " << getpid();

    // 服务器默认名称与默认监听端口。
	std::string serverName = "ChatServer";
	int port = 80;

    // 解析命令行参数。
    // 当前支持：-p <端口号>
    int opt;
    const char* str = "p:";
    while ((opt = getopt(argc, argv, str)) != -1)
    {
        switch (opt)
        {
        case 'p':
        {
            port = atoi(optarg);
            break;
        }
        default:
            break;
        }
    }

    // 设置日志级别，降低运行时日志噪声。
    muduo::Logger::setLogLevel(muduo::Logger::WARN);

    // 创建聊天服务器，并设置工作线程数量。
    ChatServer server(port, serverName);
    server.setThreadNum(4);
    
    // 启动前短暂等待，给依赖服务留出就绪时间。
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    // 正式对外服务前，先把历史聊天数据从数据库加载到内存。
    server.initChatMessage();    

    // 启动 RabbitMQ 消费线程池，用于处理异步 SQL 任务。
    RabbitMQThreadPool pool(RABBITMQ_HOST, QUEUE_NAME, THREAD_NUM, executeMysql);
    pool.start();

    // 启动 HTTP 服务器事件循环（阻塞调用）。
    server.start();
}


docker run -dit \    
-e DASHSCOPE_API_KEY="sk-aceec39080b94940a03d0b403568bcca" \    
-e Knowledge_Base_ID="f634f159f83f4472ada5e88be6f8dacf" \ 
--name ai-httpserver-2 \    
-p 8116-8117:8116-8117 \    
huanheart/ai-service-based-on-http-framework-2 \    
tail -f /dev/null