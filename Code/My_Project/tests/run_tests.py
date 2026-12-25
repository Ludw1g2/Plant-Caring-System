# 临时目录中的配置仅用于模拟测试，不修改工程实际接线参数。
# GCC 测试不能代替 IAR 编译和上板验证；UTF-8 用于保留源码中文注释。
"""Run host-side logic tests. Configured pins and values below are simulated fixtures."""

from pathlib import Path
import re
import shutil
import subprocess
import tempfile


project = Path(__file__).resolve().parent.parent
compiler = shutil.which("gcc")
if compiler is None:
    raise SystemExit("gcc is required for these host tests")


def compile_and_run(folder, name, sources, definitions=()):
    executable = folder / (name + ".exe")
    command = [compiler, "-std=c89", "-Wall", "-Wextra", "-Werror", "-I", str(folder)]
    command.extend(definitions)
    command.extend(str(source) for source in sources)
    command.extend(["-o", str(executable)])
    subprocess.run(command, check=True)
    subprocess.run([str(executable)], check=True)


with tempfile.TemporaryDirectory(prefix="plant_tests_") as temporary:
    root = Path(temporary)
    for name in ["plant_logic.h", "plant_logic.c"]:
        shutil.copyfile(project / name, root / name)
    compile_and_run(root, "logic", [root / "plant_logic.c", project / "tests/test_logic.c"])

    base_config = (project / "app_config.h").read_text(encoding="utf-8")
    configured = {
        "LIGHT_INPUT_MODE": "INPUT_DIGITAL",
        "SOIL_AO_VALID_MIN": "100U",
        "SOIL_AO_VALID_MAX": "1900U",
        "SOIL_ADC_CHANNEL": "0U",
        "SOIL_DRY_TRIGGER": "1500U",
        "SOIL_WET_RECOVERY": "1000U",
        "LIGHT_DO_PORT": "2U",
        "LIGHT_DO_PIN": "0U",
        "LIGHT_DO_DARK_LEVEL": "0U",
        "ULTRASONIC_TRIG_PORT": "1U",
        "ULTRASONIC_TRIG_PIN": "2U",
        "ULTRASONIC_ECHO_PORT": "1U",
        "ULTRASONIC_ECHO_PIN": "3U",
        "ULTRASONIC_TRIGGER_US": "10U",
        "ULTRASONIC_MIN_DISTANCE_MM": "20U",
        "ULTRASONIC_MAX_DISTANCE_MM": "4000U",
        "WATER_LOW_TRIGGER_MM": "250U",
        "WATER_OK_RECOVERY_MM": "180U",
        "INDICATOR_PORT": "1U",
        "INDICATOR_PIN": "0U",
        "INDICATOR_ACTIVE_LEVEL": "0U",
    }
    for variant in range(8):
        folder = root / str(variant)
        folder.mkdir()
        for name in ["board.h", "sensors.h", "sensors.c", "plant_logic.h", "plant_logic.c"]:
            shutil.copyfile(project / name, folder / name)
        values = dict(configured) if variant else {}
        if variant == 0:
            values.update(SOIL_ADC_CHANNEL="PIN_UNSET",
                          LIGHT_DO_PORT="PIN_UNSET", LIGHT_DO_PIN="PIN_UNSET",
                          LIGHT_ADC_CHANNEL="PIN_UNSET",
                          ULTRASONIC_TRIG_PORT="PIN_UNSET", ULTRASONIC_TRIG_PIN="PIN_UNSET",
                          ULTRASONIC_ECHO_PORT="PIN_UNSET", ULTRASONIC_ECHO_PIN="PIN_UNSET",
                          ULTRASONIC_TRIGGER_US="0U", ULTRASONIC_MAX_DISTANCE_MM="0U",
                          INDICATOR_PORT="PIN_UNSET", INDICATOR_PIN="PIN_UNSET")
            values.update(WATER_INDICATOR_PORT="PIN_UNSET", WATER_INDICATOR_PIN="PIN_UNSET")
        if variant == 2:
            values.update(LIGHT_DO_PORT="0U", LIGHT_DO_PIN="0U")
        if variant == 3:
            values["SOIL_ADC_CHANNEL"] = "2U"
        if variant == 4:
            values.update(
                SOIL_INPUT_MODE="INPUT_DIGITAL", SOIL_DO_PORT="1U", SOIL_DO_PIN="5U",
                SOIL_DO_DRY_LEVEL="1U", LIGHT_INPUT_MODE="INPUT_ANALOG",
                LIGHT_ADC_CHANNEL="6U", LIGHT_DARK_TRIGGER="400U", LIGHT_BRIGHT_RECOVERY="700U",
                LIGHT_AO_VALID_MIN="100U", LIGHT_AO_VALID_MAX="1900U",
            )
        if variant == 5:
            values.update(SOIL_AO_VALID_MIN="VALUE_UNSET", SOIL_AO_VALID_MAX="VALUE_UNSET")
        if variant == 6:
            values.update(SOIL_AO_VALID_MIN="1900U", SOIL_AO_VALID_MAX="100U")
        if variant == 7:
            values.update(LIGHT_INPUT_MODE="INPUT_ANALOG_BANDS", LIGHT_ADC_CHANNEL="4U")
        config = base_config
        for key, value in values.items():
            config, matches = re.subn(r"(?m)^#define " + key + r" .*$", "#define " + key + " " + value, config)
            assert matches == 1, key
        (folder / "app_config.h").write_text(config, encoding="utf-8")
        compile_and_run(
            folder, "sensors", [folder / "sensors.c", folder / "plant_logic.c", project / "tests/test_sensors.c"],
            ["-DTEST_VARIANT=" + str(variant)],
        )

print("PASS all 9 host test runs; hardware measurements remain unverified")
