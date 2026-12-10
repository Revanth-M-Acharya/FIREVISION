#if defined(__QNXNTO__) && !defined(_QNX_SOURCE)
#define _QNX_SOURCE
#endif
#if defined(__QNXNTO__) && (!defined(_POSIX_C_SOURCE) || (_POSIX_C_SOURCE < 200809L))
#undef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "firevision/ipc/ipc_channel.hpp"

#ifdef __QNXNTO__

#include <cerrno>
#include <cstring>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/neutrino.h>
#include <time.h>
#include <vector>

namespace firevision::ipc {

namespace {

inline constexpr std::size_t kMaxIpcBufferBytes = 4096U;

class QnxIpcServer final : public IIpcServer {
public:
    ~QnxIpcServer() override {
        stop();
    }

    core::Status start(const std::string& attach_name) override {
        if (attach_ != nullptr) {
            return core::Status::failure(core::ErrorCode::AlreadyExists,
                                         "QNX IPC server already attached");
        }
        attach_ = ::name_attach(nullptr, attach_name.c_str(), 0U);
        if (attach_ == nullptr) {
            return core::Status::failure(core::ErrorCode::IpcError,
                                         std::string("name_attach failed: ") + std::strerror(errno));
        }
        return core::Status::success();
    }

    core::Status poll_once(RawMessageHandler handler, std::uint32_t timeout_ms) override {
        if (attach_ == nullptr) {
            return core::Status::failure(core::ErrorCode::NotInitialized,
                                         "QNX IPC server not attached");
        }

        const std::uint64_t timeout_ns = static_cast<std::uint64_t>(timeout_ms) * 1000000ULL;
        ::TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_RECEIVE, nullptr, &timeout_ns, nullptr);

        std::vector<std::uint8_t> req_buf(kMaxIpcBufferBytes);
        struct _msg_info info {};
        const rcvid_t rcvid = ::MsgReceive(attach_->chid, req_buf.data(), req_buf.size(), &info);
        if (rcvid == -1) {
            if (errno == ETIMEDOUT || errno == EINTR) {
                return core::Status::failure(core::ErrorCode::Timeout, "MsgReceive timed out");
            }
            return core::Status::failure(core::ErrorCode::IpcError,
                                         std::string("MsgReceive failed: ") + std::strerror(errno));
        }

        if (rcvid == 0) {
            // Pulse received (e.g. client disconnect notification); ignore gracefully.
            return core::Status::success();
        }

        std::vector<std::uint8_t> rep_buf(kMaxIpcBufferBytes);
        std::size_t out_rep_bytes = 0U;
        const std::size_t msg_len = (info.srcmsglen > 0) ? static_cast<std::size_t>(info.srcmsglen) : 0U;
        const core::Status handle_status = handler(
            req_buf.data(), msg_len, rep_buf.data(),
            rep_buf.size(), out_rep_bytes);

        if (!handle_status.ok()) {
            ::MsgError(rcvid, EINVAL);
            return handle_status;
        }

        if (::MsgReply(rcvid, EOK, rep_buf.data(), out_rep_bytes) == -1) {
            return core::Status::failure(core::ErrorCode::IpcError,
                                         std::string("MsgReply failed: ") + std::strerror(errno));
        }
        return core::Status::success();
    }

    void stop() noexcept override {
        if (attach_ != nullptr) {
            ::name_detach(attach_, 0U);
            attach_ = nullptr;
        }
    }

    bool is_active() const noexcept override {
        return attach_ != nullptr;
    }

private:
    name_attach_t* attach_{nullptr};
};

class QnxIpcClient final : public IIpcClient {
public:
    ~QnxIpcClient() override {
        close();
    }

    core::Status connect(const std::string& target_name) override {
        if (coid_ != -1) {
            close();
        }
        coid_ = ::name_open(target_name.c_str(), 0U);
        if (coid_ == -1) {
            return core::Status::failure(core::ErrorCode::IpcError,
                                         std::string("name_open failed: ") + std::strerror(errno));
        }
        return core::Status::success();
    }

    core::Status send(const void* req_buf,
                      std::size_t req_bytes,
                      void* rep_buf,
                      std::size_t rep_bytes) override {
        if (coid_ == -1) {
            return core::Status::failure(core::ErrorCode::NotInitialized,
                                         "QNX IPC client not connected");
        }
        const auto rc = ::MsgSend(coid_, req_buf, req_bytes, rep_buf, rep_bytes);
        if (rc == -1) {
            return core::Status::failure(core::ErrorCode::IpcError,
                                         std::string("MsgSend failed: ") + std::strerror(errno));
        }
        return core::Status::success();
    }

    void close() noexcept override {
        if (coid_ != -1) {
            ::name_close(coid_);
            coid_ = -1;
        }
    }

    bool is_connected() const noexcept override {
        return coid_ != -1;
    }

private:
    int coid_{-1};
};

} // namespace

core::Result<std::unique_ptr<IIpcServer>> create_qnx_ipc_server() {
    return std::unique_ptr<IIpcServer>(std::make_unique<QnxIpcServer>());
}

core::Result<std::unique_ptr<IIpcClient>> create_qnx_ipc_client() {
    return std::unique_ptr<IIpcClient>(std::make_unique<QnxIpcClient>());
}

} // namespace firevision::ipc

#endif // __QNXNTO__
