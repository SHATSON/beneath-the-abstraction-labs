// main.rs - a QUIC client built on quiche: verifies the server's certificate, fetches one file
// with HTTP/0.9 over a QUIC stream, and prints a timeline of every UDP datagram.
// Usage: quicclient SERVER_IP:PORT SERVER_NAME CA_FILE PATH
use std::net::{SocketAddr, UdpSocket};
use std::time::{Duration, Instant};

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 5 {
        eprintln!("usage: quicclient SERVER_IP:PORT SERVER_NAME CA_FILE PATH");
        std::process::exit(2);
    }
    let peer: SocketAddr = args[1].parse().expect("bad address");
    let socket = UdpSocket::bind("0.0.0.0:0").unwrap();
    let local = socket.local_addr().unwrap();

    let mut config = quiche::Config::new(quiche::PROTOCOL_VERSION).unwrap();
    config.verify_peer(true);                                  // check the certificate chain...
    config.load_verify_locations_from_file(&args[3]).unwrap(); // ...against our own CA
    config.set_application_protos(&[b"hq-interop"]).unwrap();  // ALPN: HTTP/0.9 over QUIC
    config.set_max_idle_timeout(5000);
    config.set_max_recv_udp_payload_size(1350);
    config.set_max_send_udp_payload_size(1350);
    config.set_initial_max_data(10_000_000);
    config.set_initial_max_stream_data_bidi_local(1_000_000);
    config.set_initial_max_stream_data_bidi_remote(1_000_000);
    config.set_initial_max_streams_bidi(100);
    config.set_initial_max_streams_uni(100);
    let keylog = std::env::var("SSLKEYLOGFILE").ok();
    if keylog.is_some() {
        config.log_keys(); // without this, quiche never calls the key log writer
    }

    let mut scid = [0u8; quiche::MAX_CONN_ID_LEN];
    ring::rand::SecureRandom::fill(&ring::rand::SystemRandom::new(), &mut scid).unwrap();
    let scid = quiche::ConnectionId::from_ref(&scid);
    // The server name goes into the TLS ClientHello (SNI) and is checked against the certificate.
    let mut conn = quiche::connect(Some(&args[2]), &scid, local, peer, &mut config).unwrap();
    if let Some(path) = keylog {
        let f = std::fs::OpenOptions::new().create(true).append(true).open(path).unwrap();
        conn.set_keylog(Box::new(f));
    }

    let start = Instant::now();
    let ms = |t: Instant| t.duration_since(start).as_secs_f64() * 1000.0;
    let (mut buf, mut out) = ([0u8; 65535], [0u8; 1350]);
    let (mut req_sent, mut body, mut established_at) = (false, 0usize, None);

    loop {
        // send everything quiche wants to send
        loop {
            match conn.send(&mut out) {
                Ok((n, info)) => {
                    socket.send_to(&out[..n], info.to).unwrap();
                    println!("{:7.1} ms  sent     {:5} bytes", ms(Instant::now()), n);
                }
                Err(quiche::Error::Done) => break,
                Err(e) => panic!("send failed: {e:?}"),
            }
        }
        if conn.is_closed() {
            break;
        }
        // wait for a datagram, or for quiche's next timer
        let timeout = conn.timeout().unwrap_or(Duration::from_secs(1));
        socket.set_read_timeout(Some(timeout.max(Duration::from_millis(1)))).unwrap();
        match socket.recv_from(&mut buf) {
            Ok((n, from)) => {
                println!("{:7.1} ms  received {:5} bytes", ms(Instant::now()), n);
                if let Err(e) = conn.recv(&mut buf[..n], quiche::RecvInfo { from, to: local }) {
                    println!("           recv error: {e:?}");
                }
            }
            Err(_) => conn.on_timeout(),
        }
        if conn.is_established() && established_at.is_none() {
            established_at = Some(Instant::now());
            println!("{:7.1} ms  handshake complete: ALPN {}, peer certificate verified",
                     ms(Instant::now()), String::from_utf8_lossy(conn.application_proto()));
        }
        if conn.is_established() && !req_sent {
            let req = format!("GET {}\r\n", args[4]);
            conn.stream_send(0, req.as_bytes(), true).unwrap();  // client-initiated bidi stream 0
            req_sent = true;
        }
        for s in conn.readable() {
            while let Ok((n, fin)) = conn.stream_recv(s, &mut buf) {
                if body == 0 {
                    println!("           first response bytes: {:?}", String::from_utf8_lossy(&buf[..n.min(20)]));
                }
                body += n;
                if fin {
                    println!("{:7.1} ms  stream {s} finished: {body} bytes", ms(Instant::now()));
                    conn.close(true, 0x00, b"done").ok();
                }
            }
        }
    }
    let st = conn.stats();
    println!("packets sent {}, received {}, lost {}; peer error {:?}", st.sent, st.recv, st.lost,
             conn.peer_error().map(|e| e.error_code));
}
