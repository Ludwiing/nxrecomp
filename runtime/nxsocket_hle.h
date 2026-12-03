#pragma once
#include "nxrt.h"

void nx_socket_eventfd(Ctx *c);
void nx_socket_eventfd_read(Ctx *c);
void nx_socket_eventfd_write(Ctx *c);
void nx_socket_nosf_eventfd(Ctx *c);
void nx_socket_nosf_eventfd_close(Ctx *c);
void nx_socket_nosf_eventfd_trigger(Ctx *c);
void nx_socket_poll(Ctx *c);
void nx_socket_no_error(Ctx *c);
