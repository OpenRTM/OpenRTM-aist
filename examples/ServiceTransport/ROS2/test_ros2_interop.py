#!/usr/bin/env python3
"""@if jp 独立プロセスのROS 2クライアント・サーバーと相互運用を検証する。
@else Verify interoperability with independent ROS 2 client/server processes. @endif
"""
import os
import queue
import signal
import subprocess
import sys
import threading
import time

# Set discovery isolation before importing rclpy / loading the RMW implementation.
os.environ.setdefault("ROS_DOMAIN_ID", str(42 + os.getpid() % 30))
os.environ.setdefault("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST")
import rclpy
from example_interfaces.srv import AddTwoInts


def stop(process):
    """@if jp 起動したプロセス群だけを終了する。 @else Stop only the process group started here. @endif"""
    if process is not None and process.poll() is None:
        os.killpg(process.pid, signal.SIGTERM)
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait(timeout=5)


def wait_line(lines, expected, process):
    """@if jp RTCテストから制御応答を待つ。 @else Wait for an RTC test control response. @endif"""
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        try:
            line = lines.get(timeout=0.2)
        except queue.Empty:
            if process.poll() is not None:
                raise RuntimeError(f"RTC process exited: {process.returncode}, expected {expected}")
            continue
        if line == expected:
            return
    raise TimeoutError(f"RTC did not report {expected}")


def read_lines(process, lines):
    """@if jp RTCの標準出力を保存して制御待ちへ渡す。 @else Forward RTC output to the control queue. @endif"""
    for line in process.stdout:
        print(line.rstrip(), flush=True)
        lines.put(line.strip())


def call(node, client, a, b):
    """@if jp ROSクライアントから要求を送って加算結果を照合する。 @else Send a ROS request and verify its sum. @endif"""
    assert client.wait_for_service(timeout_sec=10), "ROS service not discovered"
    request = AddTwoInts.Request(a=a, b=b)
    future = client.call_async(request)
    rclpy.spin_until_future_complete(node, future, timeout_sec=10)
    assert future.done(), "ROS service response timed out"
    assert future.result().sum == a + b, (a, b, future.result().sum)
    print(f"PASS ROS2 -> RTC: {a} + {b} = {future.result().sum}", flush=True)


def wait_removed(client):
    """@if jp 停止したサービスがROSの探索結果から消えることを確認する。 @else Verify removal from the ROS service graph. @endif"""
    deadline = time.monotonic() + 10
    while client.service_is_ready() and time.monotonic() < deadline:
        time.sleep(0.05)
    assert not client.service_is_ready(), "service still advertised after stop/disconnect"


def main():
    """@if jp 双方向呼び出しと再接続を実行する。 @else Exercise both directions and reconnection. @endif"""
    executable, module = sys.argv[1:]
    remote = f"/openrtm_interop_{os.getpid()}/ros_server"
    local = f"/openrtm_interop_{os.getpid()}/rtc_server"
    server = rtc = node = None
    rclpy.init()
    try:
        node = rclpy.create_node("openrtm_independent_ros_client")
        server = subprocess.Popen([
            "ros2", "run", "demo_nodes_cpp", "add_two_ints_server",
            "--ros-args", "-r", "add_two_ints:=" + remote], start_new_session=True)
        subprocess.run([executable, module, "outbound", remote], check=True, timeout=35)
        stop(server)
        server = None
        rtc = subprocess.Popen([executable, module, "inbound", local], stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                               bufsize=1, start_new_session=True)
        lines = queue.Queue()
        reader = threading.Thread(target=read_lines, args=(rtc, lines), daemon=True)
        reader.start()
        wait_line(lines, "READY", rtc)
        client = node.create_client(AddTwoInts, local)
        for a, b in [(2, 3), (-7, 12), (5000000000, -2000000000),
                     (2**63 - 1, 0), (-2**63, 0)]:
            call(node, client, a, b)
        other_client = node.create_client(AddTwoInts, local)
        assert other_client.wait_for_service(timeout_sec=10)
        # Keep concurrent requests within the ROS client's default KEEP_LAST depth.
        for i in range(10):
            requests = [
                (client.call_async(AddTwoInts.Request(a=100 + i, b=1000)), 1100 + i),
                (other_client.call_async(AddTwoInts.Request(a=-100 - i, b=7)), -93 - i),
            ]
            for future, expected in requests:
                rclpy.spin_until_future_complete(node, future, timeout_sec=5)
                assert future.done() and future.result().sum == expected, "DDS reply correlated to wrong ROS client"
        node.destroy_client(other_client)
        print("PASS concurrent ROS clients and DDS response identities", flush=True)
        # AddTwoInts has no error field: an RTC exception must not fabricate a sum.
        failed = client.call_async(AddTwoInts.Request(a=2**63 - 1, b=1))
        rclpy.spin_until_future_complete(node, failed, timeout_sec=0.4)
        assert not failed.done(), "RTC exception produced a successful-looking ROS response"
        client.remove_pending_request(failed)
        print("PASS RTC exception does not fabricate a response", flush=True)
        for command, acknowledgement in [("pause", "PAUSED"), ("disconnect", "DISCONNECTED")]:
            rtc.stdin.write(command + "\n")
            rtc.stdin.flush()
            wait_line(lines, acknowledgement, rtc)
            wait_removed(client)
            print(f"PASS ROS service removed after {command}", flush=True)
            restart = "resume" if command == "pause" else "connect"
            rtc.stdin.write(restart + "\n")
            rtc.stdin.flush()
            wait_line(lines, "READY", rtc)
            call(node, client, 17, 25)
        rtc.stdin.write("quit\n")
        rtc.stdin.flush()
        assert rtc.wait(timeout=15) == 0, "RTC cleanup failed"
        reader.join(timeout=2)
        wait_removed(client)
        print("PASS ROS2 AddTwoInts interoperability and connector lifecycle", flush=True)
    finally:
        stop(rtc)
        stop(server)
        if node is not None:
            node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()
