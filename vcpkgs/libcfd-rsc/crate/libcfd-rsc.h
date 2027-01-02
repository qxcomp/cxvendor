#ifndef LIBCFD_RSC_H
#define LIBCFD_RSC_H

/*
 * libcfd-rsc - C API for the Rust libcfd Cloudflare Tunnel client library
 *              (https://github.com/apersomany/libcfd, Apache-2.0).
 *
 * This header declares the C ABI of libcfd-rsc.so.  The Rust ABI library
 * (libcfd-rsn.so) is a separate artefact and has no C header.
 *
 * ---------------------------------------------------------------------------
 * Return values
 *   Most calls return struct cfd_result by value.  code == CFD_OK means
 *   success.  CFD_ERR, CFD_EINVAL and CFD_EPANIC report failure.
 *
 *   On success, data is either NULL (len == 0) or bytes owned by the library.
 *   For string results the bytes are NUL-terminated and len includes the
 *   terminating NUL.  For binary results (e.g. cfd_tunnel_secret()) data is
 *   raw bytes with no NUL terminator and len is the byte count.
 *   On failure, errmsg may be a NUL-terminated message owned by the library.
 *   Release both with cfd_free_result(); never free them individually.
 *
 *   cfd_last_error() is a thread-local borrowed pointer, valid until the next
 *   libcfd-rsc call on the same thread.  It is never freed by the caller.
 *   Void calls such as the responder functions do not modify it.
 *
 * Threading
 *   cfd_quick_tunnel_create() and cfd_run() block on an internal global
 *   Tokio runtime.  Do not call either one from a thread that is already
 *   inside a Tokio runtime (including a libcfd origin callback); they detect
 *   this and return CFD_ERR.
 *
 *   Buffered origin callbacks are invoked on Tokio worker threads and must not
 *   block: do the work elsewhere and answer through the responder.  Streaming
 *   origin callbacks (*_stream) are invoked on a dedicated worker thread and
 *   may block while reading the request body.  Callbacks may run concurrently,
 *   so userdata and anything they touch must be thread-safe.  A callback must
 *   not throw a C++ exception or otherwise unwind across the C ABI.
 *   cfd_stop_fire() may be called from any thread.
 *
 * Ownership of userdata
 *   userdata pointers are passed through unchanged.  Their lifetime and
 *   thread-safety are the caller's responsibility; they must stay valid while
 *   the associated origin/connector can invoke callbacks.  Do not mutate an
 *   origin while a cfd_run() using it is active.
 *   configure_socket/configure_socket_userdata in options must remain valid
 *   while the connector/tunnel creation may open sockets or run.
 *
 * Request body
 *   Buffered handlers (cfd_origin_new / cfd_origin_set_websocket /
 *   cfd_origin_set_tcp): the request body is read completely before the C
 *   callback runs, with a hard limit of 64 MiB.  A larger body fails the
 *   request without invoking the callback.  The body and all request strings
 *   are valid only for the duration of the callback.
 *
 *   Streaming handlers (cfd_origin_new_http_stream /
 *   cfd_origin_set_websocket_stream / cfd_origin_set_tcp_stream): the callback
 *   receives request metadata and a cfd_body_reader instead of buffered bytes.
 *   The callback may block while reading the body; the library invokes it on a
 *   worker thread.  The body reader may be read during the callback or moved
 *   to one other thread and read later, but never read concurrently.  Free it
 *   with cfd_body_reader_free() when no longer needed (after EOF/error, or if
 *   you abandon it).  Request strings are valid only for the callback.
 *
 * Responders
 *   Every responder must be used exactly once, either during the callback or
 *   later from any one thread; never call the same responder concurrently.
 *   cfd_http_respond()/cfd_http_respond_stream()/cfd_http_fail() and their
 *   websocket/TCP counterparts consume the responder and free it.  Calling a
 *   responder twice, or using a pointer after it was consumed, is undefined
 *   behaviour.  If a responder is never used, the request stays pending until
 *   the tunnel shuts down and the responder allocation leaks.
 *
 *   cfd_http_respond_stream() pulls response bytes via callback; read/close
 *   may run on library threads and must not unwind across the C ABI.
 *
 * Streams
 *   A stream is created from an already-connected, owned TCP file descriptor
 *   with cfd_stream_from_tcp_fd().  The call needs a Tokio runtime context,
 *   so invoke it from an origin callback.  Once the call takes ownership the
 *   descriptor is closed when the stream is dropped; set_nonblocking/from_std
 *   failures also close it.  Validation failures (NULL out, fd < 0) and a
 *   missing Tokio context leave fd untouched.  A stream is consumed by
 *   cfd_ws_upgrade() or cfd_tcp_stream(); cfd_stream_free() releases one
 *   that will not be used.
 * ---------------------------------------------------------------------------
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LIBCFD_RSC_VERSION "0.4.1"
#define LIBCFD_RSC_VERSION_MAJOR 0
#define LIBCFD_RSC_VERSION_MINOR 4
#define LIBCFD_RSC_VERSION_PATCH 1

/* cfd_result.code values */
#define CFD_OK      0   /* success */
#define CFD_ERR    -1   /* operation failed (network/tunnel/origin error) */
#define CFD_EINVAL -2   /* invalid argument; errmsg is not set */
#define CFD_EPANIC -3   /* Rust panic caught at the FFI boundary (bug) */

/* cfd_edge_options.transport values */
#define CFD_TRANSPORT_AUTO 0   /* QUIC, then fall back to HTTP/2 */
#define CFD_TRANSPORT_QUIC 1   /* QUIC only */
#define CFD_TRANSPORT_H2   2   /* HTTP/2 only */

/* cfd_socket_info.kind values */
#define CFD_SOCKET_TCP 0
#define CFD_SOCKET_UDP 1

/* cfd_socket_info.purpose values */
#define CFD_SOCKET_PURPOSE_EDGE               0
#define CFD_SOCKET_PURPOSE_EDGE_DISCOVERY     1
#define CFD_SOCKET_PURPOSE_QUICK_TUNNEL_API   2
#define CFD_SOCKET_PURPOSE_UNKNOWN            -1

/* cfd_tunnel_kind() out values */
#define CFD_TUNNEL_QUICK 1
#define CFD_TUNNEL_NAMED 2

typedef struct cfd_result {
    int64_t code;     /* CFD_* */
    char   *errmsg;   /* library-owned, may be NULL */
    void   *data;     /* library-owned string, may be NULL */
    size_t  len;      /* bytes in data, including the trailing NUL */
} cfd_result;

typedef struct cfd_tunnel    cfd_tunnel;
typedef struct cfd_connector cfd_connector;
typedef struct cfd_origin    cfd_origin;
typedef struct cfd_stop      cfd_stop;
typedef struct cfd_stream    cfd_stream;
typedef struct cfd_body_reader cfd_body_reader;

typedef struct cfd_http_responder cfd_http_responder;
typedef struct cfd_ws_responder   cfd_ws_responder;
typedef struct cfd_tcp_responder  cfd_tcp_responder;

typedef struct cfd_header {
    const char *name;
    const char *value;
} cfd_header;

typedef struct cfd_http_request {
    const char        *method;
    const char        *uri;
    const cfd_header  *headers;
    size_t             header_count;
    const uint8_t     *body;        /* NULL when body_len == 0 */
    size_t             body_len;
} cfd_http_request;

/* Request metadata for streaming HTTP handlers (body is read via cfd_body_reader). */
typedef struct cfd_http_request_meta {
    const char        *method;
    const char        *uri;
    const cfd_header  *headers;
    size_t             header_count;
    uint64_t           content_length; /* UINT64_MAX when unknown */
} cfd_http_request_meta;

/*
 * HTTP origin callback.  request and responder are only guaranteed to be
 * valid for the duration of the callback (the responder may be kept and used
 * later, see "Responders" above).
 */
typedef void (*cfd_http_handler)(void *userdata,
                                 const cfd_http_request *request,
                                 cfd_http_responder *responder);

/*
 * Streaming HTTP origin callback.  request/body_reader/responder are valid for
 * the duration of the callback, but body_reader and responder may be moved to
 * one other thread and used later (never concurrently).
 */
typedef void (*cfd_http_handler_stream)(void *userdata,
                                        const cfd_http_request_meta *request,
                                        cfd_body_reader *body_reader,
                                        cfd_http_responder *responder);

/* WebSocket origin callback; same lifetime rules as cfd_http_handler. */
typedef void (*cfd_ws_handler)(void *userdata,
                               const cfd_http_request *request,
                               cfd_ws_responder *responder);

/* Streaming WebSocket origin callback (body read via cfd_body_reader). */
typedef void (*cfd_ws_handler_stream)(void *userdata,
                                      const cfd_http_request_meta *request,
                                      cfd_body_reader *body_reader,
                                      cfd_ws_responder *responder);

/* Raw TCP origin callback; same lifetime rules as cfd_http_handler. */
typedef void (*cfd_tcp_handler)(void *userdata,
                                const cfd_http_request *request,
                                cfd_tcp_responder *responder);

/* Streaming TCP origin callback (body read via cfd_body_reader). */
typedef void (*cfd_tcp_handler_stream)(void *userdata,
                                       const cfd_http_request_meta *request,
                                       cfd_body_reader *body_reader,
                                       cfd_tcp_responder *responder);

/* Called after the edge connection has registered. */
typedef void (*cfd_on_connected)(void *userdata);

/*
 * Called for each remotely-managed configuration pushed by the edge.
 * hostnames[i] and services[i] are NUL-terminated and valid only during the
 * callback; count is the number of entries in both arrays.
 */
typedef void (*cfd_on_remote_configuration)(void *userdata,
                                            int32_t version,
                                            const char *const *hostnames,
                                            const char *const *services,
                                            size_t count);

/*
 * Borrowed socket information passed to cfd_configure_socket.
 * peer is "IP:port" and is valid only during the callback.
 * fd is a borrowed OS socket descriptor; do not close it.
 */
typedef struct cfd_socket_info {
    int32_t     kind;     /* CFD_SOCKET_TCP / CFD_SOCKET_UDP */
    int32_t     purpose;  /* CFD_SOCKET_PURPOSE_* */
    const char *peer;
    int         fd;
} cfd_socket_info;

/*
 * Adjusts a socket libcfd has just created, before it binds/connects.
 * Return 0 to accept; non-zero to reject (libcfd reports an error).
 * The callback must not unwind across the C ABI.
 */
typedef int (*cfd_configure_socket)(void *userdata, const cfd_socket_info *socket);

/*
 * Quick-tunnel creation options.
 *   service_url     NULL or empty: https://api.trycloudflare.com
 *   http_timeout_ms 0: default (15000 ms)
 */
typedef struct cfd_quick_tunnel_options {
    const char *service_url;
    uint64_t    http_timeout_ms;
    cfd_configure_socket configure_socket; /* NULL: no hook */
    void                *configure_socket_userdata;
} cfd_quick_tunnel_options;

/*
 * Edge connection options.  Zero-initialise the struct to get the library
 * defaults:
 *   transport              CFD_TRANSPORT_AUTO
 *   region/edge_ip_version NULL (automatic)
 *   ca_cert_pem            NULL (system + bundled roots only)
 *   configuration_json     NULL (libcfd's default catch-all ingress)
 *   connect_timeout_ms     0: 15000 ms
 *   backoff_ms             0: 1000 ms
 *   grace_period_ms        0: 30000 ms
 *   maximum_quic_failures  0: 5; 1..255: explicit
 *   callbacks              NULL
 *   configure_socket       NULL (no hook)
 *
 * ca_cert_pem and configuration_json point to byte buffers of the given
 * length and are copied before this struct is forgotten.
 */
typedef struct cfd_edge_options {
    int32_t      transport;
    const char  *region;
    const char  *edge_ip_version;
    const uint8_t *ca_cert_pem;
    size_t        ca_cert_pem_len;
    const uint8_t *configuration_json;
    size_t        configuration_json_len;
    uint64_t      connect_timeout_ms;
    uint64_t      backoff_ms;
    uint64_t      grace_period_ms;
    int32_t       maximum_quic_failures;

    cfd_on_connected          on_connected;
    void                     *on_connected_userdata;
    cfd_on_remote_configuration on_remote_configuration;
    void                     *on_remote_configuration_userdata;
    cfd_configure_socket configure_socket; /* NULL: no hook */
    void                *configure_socket_userdata;
} cfd_edge_options;

/* ----------------------------------------------------------------------- */
/* Results and errors                                                       */
/* ----------------------------------------------------------------------- */

/* Borrowed thread-local error message; NULL if the last call succeeded. */
const char *cfd_last_error(void);

/* Library version string (static, never freed). */
const char *cfd_version(void);

/* Frees errmsg and data in *result and zeroes the struct.  NULL is allowed.
 * Call it at most once per result. */
void cfd_free_result(cfd_result *result);

/* ----------------------------------------------------------------------- */
/* Tunnels                                                                  */
/* ----------------------------------------------------------------------- */

/*
 * Creates a quick tunnel through the trycloudflare.com HTTP API.  Blocks on
 * the internal runtime.  Returns the tunnel in *out; free it with
 * cfd_tunnel_free().
 */
cfd_result cfd_quick_tunnel_create(const cfd_quick_tunnel_options *options,
                                   cfd_tunnel **out);

/* Loads cloudflared credentials.  Does not block on the network. */
cfd_result cfd_named_tunnel_from_file(const char *path, cfd_tunnel **out);

/* Parses a Cloudflare dashboard connector token.  Does not block. */
cfd_result cfd_named_tunnel_from_token(const char *token, cfd_tunnel **out);

void cfd_tunnel_free(cfd_tunnel *tunnel);

/* Imports a tunnel from libcfd JSON (Tunnel serde format). */
cfd_result cfd_tunnel_from_json(const char *json, cfd_tunnel **out);

/* Exports tunnel as libcfd JSON. Contains secrets; handle as sensitive data. */
cfd_result cfd_tunnel_to_json(const cfd_tunnel *tunnel);

/*
 * Quick tunnels: data is the public https://<name>.trycloudflare.com URL.
 * Named tunnels have no public URL: success with data == NULL, len == 0.
 */
cfd_result cfd_tunnel_url(const cfd_tunnel *tunnel);

/* CFD_TUNNEL_QUICK / CFD_TUNNEL_NAMED. */
cfd_result cfd_tunnel_kind(const cfd_tunnel *tunnel, int32_t *out_kind);

/* Quick tunnel fields; named tunnels return success with data == NULL. */
cfd_result cfd_tunnel_name(const cfd_tunnel *tunnel);
cfd_result cfd_tunnel_hostname(const cfd_tunnel *tunnel);

/* Named tunnel endpoint; quick tunnels return success with data == NULL. */
cfd_result cfd_tunnel_endpoint(const cfd_tunnel *tunnel);

/* Registration secret bytes in result.data/len (no NUL). Sensitive. */
cfd_result cfd_tunnel_secret(const cfd_tunnel *tunnel);

/* The tunnel id (UUID string). */
cfd_result cfd_tunnel_identifier(const cfd_tunnel *tunnel);

/* The account tag that owns the tunnel. */
cfd_result cfd_tunnel_account_tag(const cfd_tunnel *tunnel);

/* ----------------------------------------------------------------------- */
/* Origins                                                                  */
/* ----------------------------------------------------------------------- */

/* Creates an origin with a mandatory HTTP handler.  Free with cfd_origin_free. */
cfd_result cfd_origin_new(cfd_http_handler http, void *userdata,
                          cfd_origin **out);

/* Creates an origin whose HTTP handler receives a streaming request body. */
cfd_result cfd_origin_new_http_stream(cfd_http_handler_stream http, void *userdata,
                                      cfd_origin **out);

/* Adds (or, with ws == NULL, removes) the WebSocket handler. */
cfd_result cfd_origin_set_websocket(cfd_origin *origin,
                                    cfd_ws_handler ws, void *userdata);

cfd_result cfd_origin_set_websocket_stream(cfd_origin *origin,
                                           cfd_ws_handler_stream ws, void *userdata);

/* Adds (or, with tcp == NULL, removes) the raw TCP handler. */
cfd_result cfd_origin_set_tcp(cfd_origin *origin,
                              cfd_tcp_handler tcp, void *userdata);

cfd_result cfd_origin_set_tcp_stream(cfd_origin *origin,
                                     cfd_tcp_handler_stream tcp, void *userdata);

void cfd_origin_free(cfd_origin *origin);

/* ----------------------------------------------------------------------- */
/* Connector, run loop and stop token                                       */
/* ----------------------------------------------------------------------- */

/* Creates a connector from options (NULL means all defaults). */
cfd_result cfd_connector_new(const cfd_edge_options *options,
                             cfd_connector **out);

void cfd_connector_free(cfd_connector *connector);

/* Creates a stop token.  Free with cfd_stop_free after cfd_run returns. */
cfd_result cfd_stop_new(cfd_stop **out);

/* Requests shutdown; may be called from any thread, more than once. */
void cfd_stop_fire(cfd_stop *stop);

void cfd_stop_free(cfd_stop *stop);

/*
 * Runs the tunnel until stop fires or a permanent error occurs.  Blocks on
 * the internal runtime.  connector, tunnel, origin and stop must stay alive
 * until this call returns.  Returns CFD_OK on a requested shutdown.
 */
cfd_result cfd_run(cfd_connector *connector, cfd_tunnel *tunnel,
                   cfd_origin *origin, cfd_stop *stop);

/* ----------------------------------------------------------------------- */
/* Responders                                                               */
/* ----------------------------------------------------------------------- */

/* Sends an HTTP response.  Consumes responder. */
void cfd_http_respond(cfd_http_responder *responder, int status,
                      const cfd_header *headers, size_t header_count,
                      const uint8_t *body, size_t body_len);

/*
 * Response body source for cfd_http_respond_stream().
 * read returns >0 bytes read, 0 on EOF, <0 on error.
 * close is optional and, when present, is called once by the library.
 */
typedef int64_t (*cfd_response_body_read)(void *userdata, uint8_t *buf, size_t cap);
typedef void (*cfd_response_body_close)(void *userdata);

/*
 * Sends an HTTP response whose body is pulled by callback.
 * Consumes responder. content_length is UINT64_MAX when unknown.
 * content_length is currently ignored by this wrapper (libcfd 0.4.1 Body has
 * no size-hint setter); it is reserved for forward compatibility.
 */
void cfd_http_respond_stream(cfd_http_responder *responder,
                             int status,
                             const cfd_header *headers, size_t header_count,
                             cfd_response_body_read read,
                             cfd_response_body_close close,
                             void *userdata,
                             uint64_t content_length);

/*
 * Reads up to cap bytes into buf.  On success sets *out_n (0 means EOF) and
 * returns CFD_OK.  On failure returns CFD_ERR and sets cfd_last_error().
 */
int64_t cfd_body_reader_read(cfd_body_reader *reader, uint8_t *buf, size_t cap, size_t *out_n);
void cfd_body_reader_free(cfd_body_reader *reader);

/* Fails the HTTP request with message (NULL means "origin failed"). */
void cfd_http_fail(cfd_http_responder *responder, const char *message);

/*
 * Accepts a WebSocket upgrade with a fixed 101 response.  Supply
 * Sec-WebSocket-Accept and any other response headers.  Consumes responder
 * and stream.
 */
void cfd_ws_upgrade(cfd_ws_responder *responder,
                    const cfd_header *headers, size_t header_count,
                    cfd_stream *stream);

void cfd_ws_fail(cfd_ws_responder *responder, const char *message);

/* Hands a raw byte stream back for a TCP proxy request.  Consumes both. */
void cfd_tcp_stream(cfd_tcp_responder *responder, cfd_stream *stream);

void cfd_tcp_fail(cfd_tcp_responder *responder, const char *message);

/* ----------------------------------------------------------------------- */
/* Streams and WebSocket helpers                                            */
/* ----------------------------------------------------------------------- */

/*
 * Takes ownership of a connected, non-blocking TCP socket and returns a
 * stream.  Must be called with a Tokio runtime context (i.e. from a callback).
 */
cfd_result cfd_stream_from_tcp_fd(int fd, cfd_stream **out);

/* Releases a stream that will not be passed to a responder. */
void cfd_stream_free(cfd_stream *stream);

/*
 * Computes Sec-WebSocket-Accept for a Sec-WebSocket-Key value.  The result
 * is a NUL-terminated string in cfd_result.data.
 */
cfd_result cfd_websocket_accept(const char *challenge_key);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LIBCFD_RSC_H */
