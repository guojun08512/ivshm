/*
 * Copyright 6WIND S.A., 2014
 *
 * This work is licensed under the terms of the GNU GPL, version 2 or
 * (at your option) any later version.  See the COPYING file in the
 * top-level directory.
 */

#include "ivshm_platform/linux/interrupt/ivshmem_client.h"

#include <fcntl.h>
#include <glib.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <thread>

#include "slog/slog.hpp"

/* read message from the unix socket */
static auto IvshmemClientReadOneMsg(const std::shared_ptr<IvshmemClient> &client, int64_t *index, int *ifd) -> bool {
  size_t ret;
  struct msghdr msg;
  struct iovec iov[1];  // NOLINT
  union {
    struct cmsghdr cmsg;
    char control[CMSG_SPACE(sizeof(int))];  // NOLINT
  } msg_control;
  struct cmsghdr *cmsg;

  iov[0].iov_base = index;
  iov[0].iov_len = sizeof(*index);

  memset(&msg, 0, sizeof(msg));
  msg.msg_iov = iov;
  msg.msg_iovlen = 1;
  msg.msg_control = &msg_control;
  msg.msg_controllen = sizeof(msg_control);
  ret = recvmsg(client->sock_fd, &msg, 0);
  if (ret < sizeof(*index)) {
    SLOG_ERROR("ivshmem.interrupt", "cannot read message: %s", strerror(errno));
    return false;
  }
  if (ret == 0) {
    SLOG_ERROR("ivshmem.interrupt", "lost connection to server");
    return false;
  }
  *index = GINT64_FROM_LE(*index);
  *ifd = -1;

  for (cmsg = CMSG_FIRSTHDR(&msg); cmsg; cmsg = CMSG_NXTHDR(&msg, cmsg)) {
    if (cmsg->cmsg_len != CMSG_LEN(sizeof(int)) || cmsg->cmsg_level != SOL_SOCKET || cmsg->cmsg_type != SCM_RIGHTS) {
      continue;
    }

    memcpy(ifd, CMSG_DATA(cmsg), sizeof(*ifd));
  }
  return true;
}

/* free a peer when the server advertises a disconnection or when the
 * client is freed */
static void IvshmemClientFreePeer(const std::shared_ptr<IvshmemClient> &client, IvshmemClientPeer *peer) {
  unsigned vector;

  QTAILQ_REMOVE(&client->peer_list, peer, next);
  for (vector = 0; vector < peer->vectors_count; vector++) {
    close(peer->vectors[vector]);
  }

  g_free(peer);
}

/* handle message coming from server (new peer, new vectors) */
static auto IvshmemClientHandleServerMsg(const std::shared_ptr<IvshmemClient> &client) -> bool {
  IvshmemClientPeer *peer;
  int64_t peer_id = -1;
  int ifd = -1;

  if (!IvshmemClientReadOneMsg(client, &peer_id, &ifd)) {
    return false;
  }

  /* can return a peer or the local client */
  peer = IvshmemClientSearchPeer(client, peer_id);

  /* delete peer */
  if (ifd == -1) {
    if (peer == nullptr || peer == &client->local) {
      SLOG_ERROR("ivshmem.interrupt",
                 "receive delete for invalid "
                 "peer %" PRId64,
                 peer_id);
      return false;
    }

    SLOG_DEBUG("ivshmem.interrupt", "delete peer id = %" PRId64, peer_id);
    IvshmemClientFreePeer(client, peer);
    return true;
  }

  /* new peer */
  if (peer == nullptr) {
    peer = static_cast<IvshmemClientPeer *>(g_malloc0(sizeof(*peer)));
    peer->id = peer_id;
    peer->vectors_count = 0;
    QTAILQ_INSERT_TAIL(&client->peer_list, peer, next);
    SLOG_DEBUG("ivshmem.interrupt", "new peer id = %" PRId64, peer_id);
  }

  /* new vector */
  SLOG_DEBUG("ivshmem.interrupt", "new vector %d (ifd=%d) for peer id %" PRId64, peer->vectors_count, ifd, peer->id);
  if (peer->vectors_count >= G_N_ELEMENTS(peer->vectors)) {
    SLOG_ERROR("ivshmem.interrupt", "Too many vectors received, failing");
    return false;
  }

  peer->vectors[peer->vectors_count] = ifd;
  peer->vectors_count++;

  return true;
}

/* create and connect to the unix socket */
auto IvshmemClientConnect(const std::shared_ptr<IvshmemClient> &client) -> bool {
  struct sockaddr_un s_un;
  int ifd = -1;
  int64_t tmp = -1;

  SLOG_DEBUG("ivshmem.interrupt", "connect to client %s", client->unix_path_.c_str());
  client->sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (client->sock_fd < 0) {
    SLOG_ERROR("ivshmem.interrupt", "cannot create socket: %s", strerror(errno));
    return false;
  }

  s_un.sun_family = AF_UNIX;
  size_t ret = snprintf(s_un.sun_path, sizeof(s_un.sun_path), "%s", client->unix_path_.c_str());
  if (ret < 0 || ret >= sizeof(s_un.sun_path)) {
    SLOG_ERROR("ivshmem.interrupt", "could not copy unix socket path");
    close(client->sock_fd);
    client->sock_fd = -1;
    return false;
  }

  if (connect(client->sock_fd, reinterpret_cast<struct sockaddr *>(&s_un), sizeof(s_un)) < 0) {
    SLOG_ERROR("ivshmem.interrupt", "cannot connect to %s: %s", s_un.sun_path, strerror(errno));
    close(client->sock_fd);
    client->sock_fd = -1;
    return false;
  }

  /* first, we expect a protocol version */
  if (!IvshmemClientReadOneMsg(client, &tmp, &ifd) || (tmp != IVSHMEM_PROTOCOL_VERSION) || ifd != -1) {
    SLOG_ERROR("ivshmem.interrupt", "cannot read from server");
    close(client->sock_fd);
    client->sock_fd = -1;
    return false;
  }

  /* then, we expect our index + a ifd == -1 */
  if (!IvshmemClientReadOneMsg(client, &client->local.id, &ifd) || client->local.id < 0 || ifd != -1) {
    SLOG_ERROR("ivshmem.interrupt", "cannot read from server (2)");
    close(client->sock_fd);
    client->sock_fd = -1;
    return false;
  }
  SLOG_DEBUG("ivshmem.interrupt", "our_id=%" PRId64, client->local.id);

  /* now, we expect shared mem ifd + a -1 index, note that shm ifd
   * is not used */
  if (!IvshmemClientReadOneMsg(client, &tmp, &ifd) || tmp != -1 || ifd < 0) {
    if (ifd >= 0) {
      close(ifd);
    }
    SLOG_ERROR("ivshmem.interrupt", "cannot read from server (3)");
    close(client->sock_fd);
    client->sock_fd = -1;
    return false;
  }
  client->shm_fd = ifd;
  SLOG_DEBUG("ivshmem.interrupt", "shm_fd=%d", ifd);
  return true;
}

/* close connection to the server, and free all peer structures */
void IvshmemClientClose(const std::shared_ptr<IvshmemClient> &client) {
  IvshmemClientPeer *peer;
  SLOG_DEBUG("ivshmem.interrupt", "close client");

  while ((peer = QTAILQ_FIRST(&client->peer_list)) != nullptr) {
    IvshmemClientFreePeer(client, peer);
  }

  close(client->shm_fd);
  client->shm_fd = -1;
  close(client->sock_fd);
  client->sock_fd = -1;
  client->local.id = -1;
  for (int &vector : client->local.vectors) {
    close(vector);
    vector = -1;
  }
  client->local.vectors_count = 0;
}

/* get the fd_set according to the unix socket and peer list */
void IvshmemClientGetFds(const std::shared_ptr<IvshmemClient> &client, fd_set *fds, int *maxfd) {
  int ifd;
  unsigned vector;

  FD_SET(client->sock_fd, fds);
  if (client->sock_fd >= *maxfd) {
    *maxfd = client->sock_fd + 1;
  }

  for (vector = 0; vector < client->local.vectors_count; vector++) {
    ifd = client->local.vectors[vector];
    FD_SET(ifd, fds);
    if (ifd >= *maxfd) {
      *maxfd = ifd + 1;
    }
  }
}

/* handle events from eventfd: just print a message on notification */
auto IvshmemClientHandleEventByPeer(const std::shared_ptr<IvshmemClient> &client, int vector_id,
                                    std::int64_t timeout_ms) -> bool {
  IvshmemClientPeer *peer;
  uint64_t kick{};  // NOLINT
  int ret = -1;
  peer = &client->local;
  std::array<epoll_event, IVSHMEM_CLIENT_MAX_VECTORS> events{};
  static int epfd = epoll_create1(0);
  if (epfd < 0) {
    SLOG_ERROR("ivshmem.interrupt", "epoll_create1 failed: %s", strerror(errno));
    return false;
  }

  for (uint32_t i = 0; i < client->local.vectors_count; ++i) {
    if (client->local.status[i]) {
      continue;
    }
    epoll_event ev_vec{};
    ev_vec.data.fd = client->local.vectors[i];
    ev_vec.events = EPOLLIN | EPOLLET;  // NOLINT
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, ev_vec.data.fd, &ev_vec) < 0) {
      SLOG_ERROR("ivshmem.interrupt", "epoll_ctl failed: %s", strerror(errno));
      // return false;
    }
    client->local.status[i] = true;
    SLOG_INFO("ivshmem.interrupt", "epoll_ctl add fd = %d, event = %d", ev_vec.data.fd, ev_vec.events);
  }

  ssize_t result = -1;
  if (timeout_ms > 0) {
    result = epoll_wait(epfd, events.data(), IVSHMEM_CLIENT_MAX_VECTORS, timeout_ms);
  } else {
    result = epoll_wait(epfd, events.data(), IVSHMEM_CLIENT_MAX_VECTORS, -1);
  }

  if (result == 0 && timeout_ms > 0) {
    SLOG_INFO("ivshmem.interrupt", "timeout_ms: %d", timeout_ms);
    return false;
  }

  if (result < 0) {
    SLOG_ERROR("ivshmem.interrupt", "epoll_wait() failed: %d", result);
    return false;
  }
  if (result > 0 && events[vector_id].data.fd == peer->vectors[vector_id]) {
    ret = read(peer->vectors[vector_id], &kick, sizeof(kick));
    if (ret <= -1) {
      SLOG_WARN("ivshmem.interrupt", "fail read vector event [%d]: %d", errno, peer->vectors[vector_id]);
      return false;
    }
    if (ret != sizeof(kick)) {
      SLOG_ERROR("ivshmem.interrupt", "fail read vector event [%d]: kick size: [%d]", errno, ret);
      return false;
    }
  }

  SLOG_DEBUG("ivshmem.interrupt", "received event on ifd %d vector %d: %" PRIu64 ", ret = %d, result = %d",
             peer->vectors[vector_id], vector_id, kick, ret, result);
  return true;
}

/* read and handle new messages on the given fd_set */
auto IvshmemClientHandleFds(const std::shared_ptr<IvshmemClient> &client, fd_set *fds, int maxfd) -> int {
  if (client->sock_fd < maxfd && FD_ISSET(client->sock_fd, fds) && !IvshmemClientHandleServerMsg(client) &&
      errno != EINTR) {
    SLOG_ERROR("ivshmem.interrupt",
               "ivshmem_client_handle_server_msg() "
               "failed");
    return -1;
  }
  return 0;
}

/* send a notification on a vector of a peer */
auto IvshmemClientNotify(const std::shared_ptr<IvshmemClient> &client, int64_t peer_id, int64_t vector_id) -> bool {
  IvshmemClientPeer *peer;
  if (client == nullptr) {
    SLOG_ERROR("ivshmem.interrupt", "invalid vector %u on peer %" PRId64, vector_id, peer_id);
    return false;
  }
  if (peer_id == client->local.id) {
    return false;
  }

  QTAILQ_FOREACH(peer, &client->peer_list, next) {
    if (peer->id == peer_id) {
      if (vector_id >= peer->vectors_count) {
        SLOG_ERROR("ivshmem.interrupt", "invalid vector %u on peer %" PRId64, vector_id, peer->id);
        return false;
      }
      int ifd = peer->vectors[vector_id];
      uint64_t kick = 1;
      if (write(ifd, &kick, sizeof(kick)) != sizeof(kick)) {
        SLOG_ERROR("ivshmem.interrupt", "could not write to %d: %s", peer->vectors[vector_id], strerror(errno));
        return false;
      }
      SLOG_DEBUG("ivshmem.interrupt", "notify: %d, vec: %d", peer_id, vector_id);
    }
  }
  return true;
}

/* lookup peer from its id */
auto IvshmemClientSearchPeer(const std::shared_ptr<IvshmemClient> &client, int64_t peer_id) -> IvshmemClientPeer * {
  IvshmemClientPeer *peer;

  if (peer_id == client->local.id) {
    return &client->local;
  }

  QTAILQ_FOREACH(peer, &client->peer_list, next) {
    if (peer->id == peer_id) {
      return peer;
    }
  }
  return nullptr;
}

/* lookup peer from its id */
auto GetAllPeerIDs(const std::shared_ptr<IvshmemClient> &client) -> std::vector<int64_t> {
  IvshmemClientPeer *peer;
  std::vector<int64_t> peer_ids;
  QTAILQ_FOREACH(peer, &client->peer_list, next) { peer_ids.emplace_back(peer->id); }
  peer_ids.emplace_back(client->local.id);
  return peer_ids;
}

auto RefreshIvshmemClient(const std::shared_ptr<IvshmemClient> &client) -> void {  // NOLINT
  epoll_event event_cache{};
  int epfd = epoll_create1(0);
  if (epfd < 0) {
    SLOG_ERROR("ivshmem.interrupt", "epoll_create1 failed: %s", strerror(errno));
    return;
  }

  epoll_event ev_sock{};
  ev_sock.events = EPOLLIN;
  ev_sock.data.fd = client->sock_fd;
  if (epoll_ctl(epfd, EPOLL_CTL_ADD, client->sock_fd, &ev_sock) < 0) {
    SLOG_ERROR("ivshmem.interrupt", "epoll_ctl failed for sock_fd %d: %s", client->sock_fd, strerror(errno));
    close(epfd);
    return;
  }

  while (true) {
    auto ret = epoll_wait(epfd, &event_cache, 1, -1);
    if (ret <= 0) {
      if (errno == EINTR) {
        SLOG_TRACE("ivshmem.interrupt", "epoll_wait interrupted, retrying");
        continue;
      }
    } else {
      IvshmemClientHandleServerMsg(client);
    }
  }
}
