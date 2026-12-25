"""Protocol checks; no real serial port is opened."""
import unittest
from server import Bridge


class ProtocolTests(unittest.TestCase):
    def test_valid_and_invalid_readings(self):
        bridge = Bridge()
        bridge.ingest("SOIL_RAW value=577 read=OK state=NORMAL ao_guard=RANGE_CHECK_ONLY")
        self.assertEqual(bridge.channels["soil"]["value"], 577)
        self.assertEqual(bridge.channels["soil"]["guard"], "RANGE_CHECK_ONLY")
        bridge.ingest("WATER_DISTANCE_MM value=NA read=TIMEOUT state=FAULT")
        self.assertIsNone(bridge.channels["water"]["value"])
        self.assertEqual(bridge.channels["water"]["state"], "FAULT")
        bridge.ingest("LIGHT_RAW value=300 read=OFFLINE state=FAULT level_guard=TWO_BANDS input=ADC_BANDS")
        self.assertEqual(bridge.channels["light"]["value"], 300)
        self.assertEqual(bridge.channels["light"]["input"], "ADC_BANDS")
        self.assertEqual(bridge.channels["light"]["read"], "OFFLINE")

    def test_firmware_recovery_state_is_preserved(self):
        bridge = Bridge()
        bridge.ingest("WATER_DISTANCE_MM value=199 read=OK state=ALARM")
        self.assertEqual(bridge.channels["water"]["state"], "ALARM")
        bridge.ingest("WATER_DISTANCE_MM value=199 read=OK state=NORMAL")
        self.assertEqual(bridge.channels["water"]["state"], "NORMAL")
        self.assertEqual(len(bridge.events), 2)

    def test_partial_serial_chunks(self):
        bridge = Bridge()

        class FakeSerial:
            chunks = [b"SOIL_RAW val", b"ue=810 read=OK state=NORMAL\r\nLIGHT_",
                      b"RAW value=290 read=OK state=MONITOR_OFF\r\n"]

            def read(self, size):
                if not self.chunks:
                    bridge.stop.set()
                    return b""
                return self.chunks.pop(0)

            def close(self):
                pass

        bridge.serial = FakeSerial()
        bridge.read_loop()
        self.assertEqual(bridge.channels["soil"]["value"], 810)
        self.assertEqual(bridge.channels["light"]["value"], 290)

    def test_history_limit_and_unrelated_lines(self):
        bridge = Bridge()
        for value in range(130):
            bridge.ingest(f"LIGHT_RAW value={value} read=OK state=MONITOR_OFF")
        bridge.ingest("UART_FAULT_LATCH=1")
        bridge.ingest("not a sample")
        self.assertEqual(len(bridge.history["light"]), 120)
        self.assertEqual(len(bridge.logs), 100)
        self.assertEqual(bridge.uart_fault, 1)
        self.assertEqual(bridge.count, 130)


if __name__ == "__main__":
    unittest.main()
