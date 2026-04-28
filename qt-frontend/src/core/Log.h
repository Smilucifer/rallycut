#pragma once

#include <QDateTime>
#include <QDebug>

// 注释此行以全局禁用调试日志（发布分发时）
#define BADMINTON_DEBUG_LOG

#ifdef BADMINTON_DEBUG_LOG
#define BAD_LOG(module, ...)                                                             \
    qDebug().noquote() << QString::fromUtf8("%1 [%2]")                                   \
                              .arg(QDateTime::currentDateTime().toString("hh:mm:ss.zzz")) \
                              .arg(module)                                                \
                       << __VA_ARGS__
#else
#define BAD_LOG(module, ...) ((void)0)
#endif

// 警告和错误始终输出，不受 BADMINTON_DEBUG_LOG 控制
#define BAD_WARN(module, ...)                                                            \
    qWarning().noquote() << QString::fromUtf8("%1 [%2]")                                  \
                                .arg(QDateTime::currentDateTime().toString("hh:mm:ss.zzz")) \
                                .arg(module)                                               \
                         << __VA_ARGS__

#define BAD_ERR(module, ...)                                                             \
    qCritical().noquote() << QString::fromUtf8("%1 [%2]")                                  \
                                 .arg(QDateTime::currentDateTime().toString("hh:mm:ss.zzz")) \
                                 .arg(module)                                                \
                          << __VA_ARGS__
