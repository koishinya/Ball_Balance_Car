$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$requiredFiles = @(
    'Config/build_config.h',
    'Core/main.c',
    'Core/app_main.c',
    'Tests/board_io_test.c',
    'drug_delivery_car.syscfg',
    'docs/motor_pwm_qei_resources.md',
    'ticlang/makefile',
    'targetConfigs/MSPM0G3507.ccxml'
)

foreach ($relativePath in $requiredFiles) {
    $path = Join-Path $projectRoot $relativePath
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Missing required project file: $relativePath"
    }
}

$mainSource = Get-Content -LiteralPath (Join-Path $projectRoot 'Core/main.c') -Raw
if ($mainSource -notmatch 'BOARD_IO_TEST_MODE') {
    throw 'Core/main.c must select the board-test and application build modes.'
}

$syscfgSource = Get-Content -LiteralPath (Join-Path $projectRoot 'drug_delivery_car.syscfg') -Raw
if ($syscfgSource -notmatch 'GPIO_LED1' -or $syscfgSource -notmatch 'UART_0') {
    throw 'SysConfig must define the LED1 GPIO and UART0 used by the smoke test.'
}

$motorResourceFragments = @(
    'MOTOR_PWM.$name = "PWM_MOTOR";',
    'MOTOR_PWM.timerCount = 4000;',
    'MOTOR_PWM.enableShadowLoad = true;',
    'MOTOR_PWM.peripheral.$assign = "TIMG7";',
    'MOTOR_PWM.peripheral.ccp0Pin.$assign = "PA28";',
    'MOTOR_PWM.peripheral.ccp1Pin.$assign = "PA31";',
    'RIGHT_ENCODER.$name = "QEI_RIGHT";',
    'RIGHT_ENCODER.peripheral.$assign = "TIMG8";',
    'RIGHT_ENCODER.peripheral.ccp0Pin.$assign = "PA29";',
    'RIGHT_ENCODER.peripheral.ccp1Pin.$assign = "PA30";',
    'TB6612_CONTROL.$name = "GPIO_TB6612";',
    'TB6612_CONTROL.associatedPins[0].assignedPin = "4";',
    'TB6612_CONTROL.associatedPins[1].assignedPin = "12";',
    'TB6612_CONTROL.associatedPins[2].assignedPin = "6";',
    'TB6612_CONTROL.associatedPins[3].assignedPin = "7";',
    'TB6612_CONTROL.associatedPins[4].assignedPin = "0";',
    'LEFT_ENCODER.$name = "GPIO_ENCODER_LEFT";',
    'LEFT_ENCODER.associatedPins[0].assignedPin = "8";',
    'LEFT_ENCODER.associatedPins[1].assignedPin = "9";',
    'LEFT_ENCODER.associatedPins[0].polarity = "RISE_FALL";',
    'LEFT_ENCODER.associatedPins[1].polarity = "RISE_FALL";'
)

foreach ($fragment in $motorResourceFragments) {
    if (-not $syscfgSource.Contains($fragment)) {
        throw "SysConfig motor resource is missing: $fragment"
    }
}

Write-Host 'PASS: project source layout and smoke-test dependencies are present.'
