#include "mainwindow.h"
#include "ui_mainwindow.h"
#include    <QtNetwork>


void MainWindow::updateClientCount()
{
    // 从后往前遍历，安全删除
    for (int i = tcpClientList.size() - 1; i >= 0; --i) {
        QTcpSocket *socket = tcpClientList.at(i);
        if (socket == nullptr || socket->state() == QAbstractSocket::UnconnectedState) {
            // 同步从下拉框中移除（通过指针匹配）
            for (int j = 0; j < ui->comboClients->count(); ++j) {
                if (ui->comboClients->itemData(j).value<QTcpSocket*>() == socket) {
                    ui->comboClients->removeItem(j);
                    break;
                }
            }
            tcpClientList.removeAt(i);
        }
    }

    int count = tcpClientList.size();
    labClientNum->setText(QString("当前在线客户端: %1").arg(count));
}

QString MainWindow::getLocalIP()
{//获取本机IPv4地址
    QString hostName=QHostInfo::localHostName();//本地主机名
    QHostInfo   hostInfo=QHostInfo::fromName(hostName);
    QString   localIP="";

    QList<QHostAddress> addList=hostInfo.addresses();//

    if (!addList.isEmpty())
    for (int i=0;i<addList.count();i++)
    {
        QHostAddress aHost=addList.at(i);
        if (QAbstractSocket::IPv4Protocol==aHost.protocol())
        {
            localIP=aHost.toString();
            break;
        }
    }
    return localIP;
}

void MainWindow::closeEvent(QCloseEvent *event)
{//关闭窗口时停止监听
    on_actStop_triggered(); // 复用停止逻辑，防止资源泄漏
    event->accept();
}

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    LabListen=new QLabel("监听状态:");
    LabListen->setMinimumWidth(150);
    ui->statusBar->addWidget(LabListen);

    LabSocketState=new QLabel("Socket状态：");//
    LabSocketState->setMinimumWidth(200);
    ui->statusBar->addWidget(LabSocketState);

    labClientNum = new QLabel("客户端个数:");
    labClientNum->setMinimumWidth(200);
    ui->statusBar->addWidget(labClientNum);

    QString localIP=getLocalIP();//本机IP
    this->setWindowTitle(this->windowTitle()+"----本机IP："+localIP);
    ui->comboIP->addItem(localIP);
    // ★ 初始化为 0
    updateClientCount();
    tcpServer=new QTcpServer(this);
    connect(tcpServer,SIGNAL(newConnection()),this,SLOT(onNewConnection()));
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::onNewConnection()
{
    QTcpSocket *newSocket = tcpServer->nextPendingConnection(); // 创建新 socket
    tcpClientList.append(newSocket); // ★ 加入列表管理

    // 生成一个唯一标识，比如 "IP:Port"
    QString clientInfo = newSocket->peerAddress().toString() + ":" + QString::number(newSocket->peerPort());

    // ★ 重点：把这个标识加到下拉框里
    // 利用 QVariant 把 socket 的指针存进下拉框的 userData 里，方便后续直接取出来
    ui->comboClients->addItem(clientInfo, QVariant::fromValue(newSocket));
    // 绑定信号与槽
    // ★ 注意：因为是多客户端，不要再连 connected() 了，直接处理 disconnected 和 readyRead
    connect(newSocket, SIGNAL(disconnected()), this, SLOT(onClientDisconnected()));
    connect(newSocket, SIGNAL(stateChanged(QAbstractSocket::SocketState)),
            this, SLOT(onSocketStateChange(QAbstractSocket::SocketState)));
    connect(newSocket, SIGNAL(readyRead()), this, SLOT(onSocketReadyRead()));
    updateClientCount();
}

void MainWindow::onSocketStateChange(QAbstractSocket::SocketState socketState)
{//socket状态变化时
    switch(socketState)
    {
    case QAbstractSocket::UnconnectedState:
        LabSocketState->setText("scoket状态：UnconnectedState");
        break;
    case QAbstractSocket::HostLookupState:
        LabSocketState->setText("scoket状态：HostLookupState");
        break;
    case QAbstractSocket::ConnectingState:
        LabSocketState->setText("scoket状态：ConnectingState");
        break;

    case QAbstractSocket::ConnectedState:
        LabSocketState->setText("scoket状态：ConnectedState");
        break;

    case QAbstractSocket::BoundState:
        LabSocketState->setText("scoket状态：BoundState");
        break;

    case QAbstractSocket::ClosingState:
        LabSocketState->setText("scoket状态：ClosingState");
        break;

    case QAbstractSocket::ListeningState:
        LabSocketState->setText("scoket状态：ListeningState");
    }
}


void MainWindow::onClientDisconnected()
{
    // ★ 核心技巧：sender() 可以获取触发当前槽函数的那个对象
    QTcpSocket *clientSocket = qobject_cast<QTcpSocket*>(sender());
    if (!clientSocket) return;

    // 从列表移除
    tcpClientList.removeOne(clientSocket);

    // ★ 重点：从下拉框中移除
    // 遍历下拉框，找到存储了该 socket 指针的那一项并删掉
    for (int i = 0; i < ui->comboClients->count(); ++i) {
        QVariant data = ui->comboClients->itemData(i);
        if (data.value<QTcpSocket*>() == clientSocket) {
            ui->comboClients->removeItem(i);
            break;
        }
    }

    ui->plainTextEdit->appendPlainText("**客户端断开");
    clientSocket->deleteLater();
    updateClientCount();
}

void MainWindow::onSocketReadyRead()
{
    // ★ 获取是哪个 socket 发来的数据
    QTcpSocket *clientSocket = qobject_cast<QTcpSocket*>(sender());
    if (!clientSocket) return;

    // 读取数据
    while(clientSocket->canReadLine()) {
        QString msg = QString::fromUtf8(clientSocket->readLine());
        // 最好在显示的时候带上是谁发来的
        QString clientInfo = clientSocket->peerAddress().toString() + ":" + QString::number(clientSocket->peerPort());
        ui->plainTextEdit->appendPlainText("[in from " + clientInfo + "] " + msg);
    }
}

void MainWindow::on_actStart_triggered()
{//开始监听
    QString     IP=ui->comboIP->currentText();//IP地址
    quint16     port=ui->spinPort->value();//端口
    QHostAddress    addr(IP);
    tcpServer->listen(addr,port);//
//    tcpServer->listen(QHostAddress::LocalHost,port);// Equivalent to QHostAddress("127.0.0.1").
    ui->plainTextEdit->appendPlainText("**开始监听...");
    ui->plainTextEdit->appendPlainText("**服务器地址："
                       +tcpServer->serverAddress().toString());
    ui->plainTextEdit->appendPlainText("**服务器端口："
                       +QString::number(tcpServer->serverPort()));

    ui->actStart->setEnabled(false);
    ui->actStop->setEnabled(true);

    LabListen->setText("监听状态：正在监听");
}

void MainWindow::on_actStop_triggered()
{//停止监听
    if (tcpServer->isListening())
    {
        // 踢掉所有客户端
        for (QTcpSocket *client : tcpClientList) {
            // 先断开信号连接，防止触发 onClientDisconnected 导致重复删除
            disconnect(client, nullptr, this, nullptr);
            client->disconnectFromHost();
            client->deleteLater();
        }
        tcpClientList.clear();

        // ★ 更新 Label 显示
        updateClientCount();

        tcpServer->close();
        ui->actStart->setEnabled(true);
        ui->actStop->setEnabled(false);
        LabListen->setText("监听状态：已停止监听");
    }
}

void MainWindow::on_actClear_triggered()
{
    ui->plainTextEdit->clear();
}

//单播策略的核心就是：UI 控件的选中状态 同步 后台容器的对象状态。用户选什么，你就发什么；用户选中的东西掉了，你就得让 UI 把那一项删掉。
void MainWindow::on_btnSend_clicked()
{
    QString msg = ui->editMsg->text();
    if (msg.isEmpty()) return;

    // ★ 重点：获取当前下拉框选中的客户端
    int currentIndex = ui->comboClients->currentIndex();
    if (currentIndex < 0) {
        ui->plainTextEdit->appendPlainText("**请先选择要发送的客户端！");
        return;
    }

    // 从下拉框的 userData 中取出我们刚才存进去的 socket 指针
    QVariant data = ui->comboClients->itemData(currentIndex);
    QTcpSocket *targetSocket = data.value<QTcpSocket*>();

    // 安全检查：确保这个 socket 真的还活着且连着的
    if (targetSocket && targetSocket->state() == QAbstractSocket::ConnectedState) {
        QByteArray str = msg.toUtf8();
        str.append('\n');
        targetSocket->write(str); // 只给这一个发

        ui->plainTextEdit->appendPlainText("[out to " + ui->comboClients->currentText() + "] " + msg);
        ui->editMsg->clear();
        ui->editMsg->setFocus();
    } else {
        ui->plainTextEdit->appendPlainText("**该客户端已离线，发送失败！");
    }
}

void MainWindow::on_actHostInfo_triggered()
{//获取本机地址
    QString hostName=QHostInfo::localHostName();//本地主机名
    ui->plainTextEdit->appendPlainText("本机主机名："+hostName+"\n");
    QHostInfo   hostInfo=QHostInfo::fromName(hostName);

    QList<QHostAddress> addList=hostInfo.addresses();//
    if (!addList.isEmpty())
    for (int i=0;i<addList.count();i++)
    {
        QHostAddress aHost=addList.at(i);
        if (QAbstractSocket::IPv4Protocol==aHost.protocol())
        {
            QString IP=aHost.toString();
            ui->plainTextEdit->appendPlainText("本机IP地址："+aHost.toString());
            if (ui->comboIP->findText(IP)<0)
                ui->comboIP->addItem(IP);
        }
    }

}
