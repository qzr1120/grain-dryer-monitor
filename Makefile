TARGET = temp
CC=gcc
SRCS = main.c
OBJS = $(SRCS:.c=.o)

# 项目头文件、MySQL 头文件路径
CPPFLAGS = -I./inc $(shell mysql_config --cflags)

# 警告、调试和线程支持
CFLAGS = -Wall -Wextra -g -pthread

# MySQL 客户端链接参数
MYSQL_LIBS = $(shell mysql_config --libs)

LIBS = -L./src -ldb -lFB -lusart -ltcp $(MYSQL_LIBS) -pthread
LIBFLAGS += -Wl,-rpath,'$$ORIGIN/src'

STATICLINK ?= 0

ifeq ($(STATICLINK),1)
  LIBFLAGS += -static
endif

#开始编译 
all:$(OBJS) libs
	$(CC) $(LIBFLAGS) -o $(TARGET) $(OBJS) $(LIBS)
libs:
	$(MAKE) -C ./src

# 上层公共头文件依赖
main.o: main.c inc/datahead.h inc/db_mysql.h \
        inc/fb_display.h inc/rs485_recv.h inc/tcp_send.h



%.o:%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm $(OBJS)

