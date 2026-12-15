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
inline constexpr const char* kQnxLocalNamePrefix = "/dev/name/local/";

std::string normalize_qnx_attach_name(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool prev_slash = false;
    for (const char ch : raw) {
        if (ch == '/') {
            if (!out.empty() && !prev_slash) {
                out.push_back('/');
            }
            prev_slash = true;
        } else {
            out.push_back(ch);
            prev_slash = false;
        }
    }
    while (!out.empty() && out.back() == '/') {
        out.pop_back();
    }
    return out;
}

std::string format_qnx_errno_detail(const char* api_name,
                                    int err_num,
                                    const std::string& full_path,
                                    const std::string& requested_name) {
    return std::string(api_name) + " failed: errno=" + std::to_string(err_num) + " (" +
           std::strerror(err_num) + "), path=" + full_path + ", requested=" + requested_name;
}

class QnxIpcServer final : public IIpcServer {
public:
    ~QnxIpcServer() override {
        stop();
    }

    core::Status start(const std::string& attach_name) override {
        if (attach_ != nullptr) {
            return core::Status::failure(core::ErrorCode::AlreadyExists,
                                         "QNX IPC server already attached at " + attach_path_);
        }
        const std::string normalized = normalize_qnx_attach_name(attach_name);
        if (normalized.empty()) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "name_attach aborted: empty IPC attach name");
        }
        const std::string full_path = std::string(kQnxLocalNamePrefix) + normalized;
        errno = 0;
        attach_ = ::name_attach(nullptr, normalized.c_str(), 0U);
        if (attach_ == nullptr) {
            const int err = errno;
            return core::Status::failure(
                core::ErrorCode::IpcError,
                format_qnx_errno_detail("name_attach", err, full_path, attach_name));
        }
        requested_name_ = attach_name;
        attach_path_ = full_path;
        return core::Status::success();
    }

    core::Status poll_once(RawMessageHandler handler, std::uint32_t timeout_ms) override {
        if (attach_ == nullptr) {
            return core::Status::failure(core::ErrorCode::NotInitialized,
                                         "QNX IPC server not attached");
        }

        const std::uint64_t timeout_ns = static_cast<std::uint64_t>(timeout_ms) * 1000000ULL;
        errno = 0;
        if (::TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_RECEIVE, nullptr, &timeout_ns, nullptr) == -1) {
            const int err = errno;
            return core::Status::failure(
                core::ErrorCode::IpcError,
                format_qnx_errno_detail("TimerTimeout", err, attach_path_, requested_name_));
        }

        std::vector<std::uint8_t> req_buf(kMaxIpcBufferBytes);
        struct _msg_info info {};
        errno = 0;
        const rcvid_t rcvid = ::MsgReceive(attach_->chid, req_buf.data(), req_buf.size(), &info);
        if (rcvid == -1) {
            const int err = errno;
            if (err == ETIMEDOUT || err == EINTR) {
                return core::Status::failure(core::ErrorCode::Timeout, "MsgReceive timed out");
            }
            return core::Status::failure(
                core::ErrorCode::IpcError,
                format_qnx_errno_detail("MsgReceive", err, attach_path_, requested_name_));
        }

        if (rcvid == 0) {
            // Pulse received (e.g. client disconnect notification); ignore gracefully.
            return core::Status::success();
        }

        const std::size_t msg_len = (info.srcmsglen > 0) ? static_cast<std::size_t>(info.srcmsglen) : 0U;
        if (msg_len >= sizeof(std::uint16_t)) {
            std::uint16_t io_type = 0U;
            std::memcpy(&io_type, req_buf.data(), sizeof(io_type));
            if (io_type == _IO_CONNECT) {
                errno = 0;
                if (::MsgReply(rcvid, EOK, nullptr, 0U) == -1) {
                    const int err = errno;
                    return core::Status::failure(
                        core::ErrorCode::IpcError,
                        format_qnx_errno_detail("MsgReply(_IO_CONNECT)", err, attach_path_, requested_name_));
                }
                return core::Status::success();
            }
            if (io_type >= _IO_BASE && io_type <= _IO_MAX) {
                (void)::MsgError(rcvid, ENOSYS);
                return core::Status::success();
            }
        }

        std::vector<std::uint8_t> rep_buf(kMaxIpcBufferBytes);
        std::size_t out_rep_bytes = 0U;
        const core::Status handle_status = handler(
            req_buf.data(), msg_len, rep_buf.data(),
            rep_buf.size(), out_rep_bytes);

        if (!handle_status.ok()) {
            errno = 0;
            if (::MsgError(rcvid, EINVAL) == -1) {
                const int err = errno;
                return core::Status::failure(
                    core::ErrorCode::IpcError,
                    handle_status.message + "; " +
                        format_qnx_errno_detail("MsgError", err, attach_path_, requested_name_));
            }
            return handle_status;
        }

        errno = 0;
        if (::MsgReply(rcvid, EOK, rep_buf.data(), out_rep_bytes) == -1) {
            const int err = errno;
            return core::Status::failure(
                core::ErrorCode::IpcError,
                format_qnx_errno_detail("MsgReply", err, attach_path_, requested_name_));
        }
        return core::Status::success();
    }

    void stop() noexcept override {
        if (attach_ != nullptr) {
            (void)::name_detach(attach_, 0U);
            attach_ = nullptr;
            attach_path_.clear();
            requested_name_.clear();
        }
    }

    bool is_active() const noexcept override {
        return attach_ != nullptr;
    }

private:
    name_attach_t* attach_{nullptr};
    std::string requested_name_{};
    std::string attach_path_{};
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
        const std::string normalized = normalize_qnx_attach_name(target_name);
        if (normalized.empty()) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "name_open aborted: empty IPC target name");
        }
        const std::string full_path = std::string(kQnxLocalNamePrefix) + normalized;
        errno = 0;
        coid_ = ::name_open(normalized.c_str(), 0U);
        if (coid_ == -1) {
            const int err = errno;
            return core::Status::failure(
                core::ErrorCode::IpcError,
                format_qnx_errno_detail("name_open", err, full_path, target_name));
        }
        requested_name_ = target_name;
        connected_path_ = full_path;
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
        errno = 0;
        const auto rc = ::MsgSend(coid_, req_buf, req_bytes, rep_buf, rep_bytes);
        if (rc == -1) {
            const int err = errno;
            return core::Status::failure(
                core::ErrorCode::IpcError,
                format_qnx_errno_detail("MsgSend", err, connected_path_, requested_name_));
        }
        return core::Status::success();
    }

    void close() noexcept override {
        if (coid_ != -1) {
            (void)::name_close(coid_);
            coid_ = -1;
            connected_path_.clear();
            requested_name_.clear();
        }
    }

    bool is_connected() const noexcept override {
        return coid_ != -1;
    }

private:
    int coid_{-1};
    std::string requested_name_{};
    std::string connected_path_{};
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
