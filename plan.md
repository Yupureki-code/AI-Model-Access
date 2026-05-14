项目开发文档

目标:一个能够访问AI大模型的项目，可以在网页端运行

## 1.ChatServer
定位:应用层使用，以http协议，用cpp-httplib开放路由供外部访问
功能:根据用户登陆信息，返回其会话列表，会话详细内容，与AI进行沟通

## 2.LLMMannger
定位:为ChatServer子模块，传递用户输入的信息，向AI提问，并返回AI的输出内容
子模块:存储各种LLMProvider的shared_ptr，以多态的方式存储各种AI厂商的大模型，如DeepSeekProvider

## 3.SessionManager
定位:ChatServer子模块，专门用来管理用户的会话，如会话列表，会话内容

## 4.DataManager
定位:SessionManager子模块，底层数据库采用SQLite，存储用户的会话列表，会话内容

## 5.前端网页构建
目的:以网站的形式，需包含用户登陆，历史会话列表，会话内容，实时AI反馈。