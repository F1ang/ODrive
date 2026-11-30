import store from "../store.js";
import * as socketio from "../comms/socketio.js";
import {wait, waitFor} from "./utils.js";
import odriveEnums from "../assets/odriveEnums.json"

// helper functions and utilities for getting ODrive values

// given a path like "odrive0.axis0.config.blah", return the value
// 获取参数，path 表示对象或文件的访问路径
export function getParam(path) {
    // 键列表
    let keys = path.split('.');
    if (store.state.ODrivesConnected[keys[0]]) {
        // ODrive对象
        let odriveObj = store.state.odrives;
        // 键
        for (const key of keys) {
            odriveObj = odriveObj[key];
        }
        return odriveObj;
    }
    else {
        console.log("getParam for " + path + " is for disconnected ODrive");
        return undefined;
    }
}

// wrapper for val field
// 获取数值，path 表示对象或文件的访问路径
export function getVal(path) {
    return getParam(path + ".val");
}

// wrapper for readonly field
// 获取只读，path 表示对象或文件的访问路径
export function getReadonly(path) {
    return getParam(path + '.readonly');
}

// 获取参数，path 表示对象或文件的访问路径
export function fetchParam(path) {
    if (store.state.serverConnected){
        socketio.sendEvent({
            type: "getProperty",
            data: {path: path},
        });
    }
}

// 解析控件输入的数值表达式，inString 为in字符串
export function parseMath(inString) {
    // given an input string that is valid arithmetic, use eval() to evaluate it
    //let allowedChars = "0123456789eE/*-+.()";
    // 发送
    let send = true;
    //for (const c of inString) {
    //    if (!allowedChars.includes(c)) {
    //        send = false;
    //    }
    //}
    if (send) {
        return eval(inString);
    }
    else {
        return false;
    }
}

// 向设备写入控件指定的值，path 表示对象或文件的访问路径，value 表示值
export function putVal(path, value) {
    console.log("path: " + path + ", val: " + value + ", type: " + typeof value);
    if (store.state.ODrivesConnected[path.split('.')[0]]) {
        if (value == Number.POSITIVE_INFINITY) {
            value = "Infinity";
        }
        else if (value == Number.NEGATIVE_INFINITY) {
            value = "-Infinity";
        }
        socketio.sendEvent({
            type: "setProperty",
            data: {path: path, val: value, type: typeof value}
        });
    }
    else {
        console.log("requesting " + path + " from disconnected odrive")
    }
}

// path is path to function, args is list of parameters
// 调用函数，path 表示对象或文件的访问路径，args 表示参数
export function callFcn(path, args = []) {
    console.log("calling function: " + path);
    socketio.sendEvent({
        type: "callFunction",
        data: {path: path, args: args}
    });
}

// ODrive次版本版本，odrive 表示目标设备在界面中的名称
export function odriveMinorVersion(odrive) {
    // given an odrive object, return the minor version
    return odrive.fw_version_minor.val;
}

// 获取单位，odrive 表示目标设备在界面中的名称，path 表示对象或文件的访问路径
export function getUnit(odrive, path) {
    // 单位
    let unit = undefined;
    // 键
    for ( const key of Object.keys(odriveUnits[odriveMinorVersion(odrive)]) ) {
        if (path.includes(key)) {
          unit = odriveUnits[odriveMinorVersion(odrive)][key];
        }
    }
    return unit;
}

// 清除错误，odrive 表示目标设备在界面中的名称，axis 表示轴
export function clearErrors(odrive, axis) {
    // odrive is odrive path like 'odrive0'
    // axis is 'axis0', etc
    // 路径列表
    let paths = [];
    // 对象或文件的访问路径
    [".error", ".motor.error", ".encoder.error", ".controller.error"].forEach((path) => {
        paths.push(odrive + axis + path);
    });
    // 对象或文件的访问路径
    paths.forEach((path) => {
        putVal(path, 0);
    })
}

// 电机校准，odrive 表示目标设备在界面中的名称，axis 表示轴
export async function motorCalibration(odrive, axis) {
    // set up our continuous fetch
    // 状态
    let state;
    // 电机错误
    let motorError;

    // 更新值列表
    let updateVals = () => {
        fetchParam(odrive + axis + ".current_state");
        fetchParam(odrive + axis + ".motor.config.phase_resistance");
        fetchParam(odrive + axis + ".motor.config.phase_inductance");
        fetchParam(odrive + axis + ".motor.is_calibrated");
        fetchParam(odrive + axis + ".motor.error")

        state = getVal(odrive + axis + ".current_state");
        motorError = getVal(odrive + axis + ".motor.error");
    }

    // set up our state watch function
    // 结束
    let end = () => {
        // return {done: boolean, data <whatever>}
        if (state != odriveEnums.AXIS_STATE_MOTOR_CALIBRATION) {
            // done 表示完成，data 表示数据
            return {done: true, data: motorError}            
        }
        else {
            // 完成
            return {done: false}
        }
    }

    // start getting live updates
    // cylic更新
    let cylicUpdate = setInterval(updateVals, 100);

    // send motor calibration command to correct odrive and axis
    putVal(odrive + axis + ".requested_state", odriveEnums.AXIS_STATE_MOTOR_CALIBRATION);

    // give it some time to start
    await wait(500);

    // only two things can happen now, either we successfully calibrate or we error out for some reason
    // 操作结果
    const result = await waitFor(end);

    // stop our parameter updates
    clearInterval(cylicUpdate);

    return result;
}

// 编码器校准，odrive 表示目标设备在界面中的名称，axis 表示轴
export async function encoderCalibration(odrive,axis) {
    // set up our continuous fetch
    // 状态
    let state;
    // 编码器错误
    let encoderError;

    // 更新值列表
    let updateVals = () => {
        fetchParam(odrive + axis + ".current_state");
        fetchParam(odrive + axis + ".encoder.is_ready");
        fetchParam(odrive + axis + ".encoder.error")

        state = getVal(odrive + axis + ".current_state");
        encoderError = getVal(odrive + axis + ".encoder.error");
    }

    // set up our state watch function
    // 结束
    let end = () => {
        // return {done: boolean, data <whatever>}
        if (state != odriveEnums.AXIS_STATE_ENCODER_OFFSET_CALIBRATION) {
            // done 表示完成，data 表示数据
            return {done: true, data: encoderError}            
        }
        else {
            // 完成
            return {done: false}
        }
    }

    // start getting live updates
    // cylic更新
    let cylicUpdate = setInterval(updateVals, 100);

    // start encoder offset cal
    putVal(odrive + axis + ".requested_state", odriveEnums.AXIS_STATE_ENCODER_OFFSET_CALIBRATION);

    // give it some time to start
    await wait(500);

    // only two things can happen now, either we successfully calibrate or we error out for some reason
    // 操作结果
    const result = await waitFor(end);

    // stop our parameter updates
    clearInterval(cylicUpdate);

    return result;
}

// standins for wizard and gui unit displays
// TODO - convert between odrive api units and user-defined units like degrees and rpm
// ODrive单位
export let odriveUnits = {
    "4": {
        "config.brake_resistance": "Ohms",
        "controller.pos_setpoint": "counts",
        "controller.vel_setpoint": "counts/s",
        "controller.current_setpoint": "Amps",
        "controller.config.vel_limit": "counts/s",
        "controller.config.vel_ramp_rate": "counts/s^2",
        "encoder.pos_estimate": "counts",
        "encoder.vel_estimate": "counts/s",
        "trap_traj.config.vel_limit": "counts/s",
        "trap_traj.config.accel_limit": "counts/s^2",
        "trap_traj.config.decel_limit": "counts/s^2",
        "motor.config.phase_resistance": "Ohms",
        "motor.config.phase_inductance": "Henries",
        "motor.config.current_lim": "Amps",
        "vbus_voltage": "Volts",
    },
    "5": {
        "config.brake_resistance": "Ohms",
        "controller.input_pos": "turns",
        "controller.input_vel": "turns/s",
        "controller.torque_setpoint": "Amps",
        "controller.input_torque": "N/m",
        "controller.config.vel_limit": "turns/s",
        "controller.config.vel_ramp_rate": "turns/s^2",
        "encoder.pos_estimate": "turns",
        "encoder.vel_estimate": "turns/s",
        "trap_traj.config.vel_limit": "turns/s",
        "trap_traj.config.accel_limit": "turns/s^2",
        "trap_traj.config.decel_limit": "turns/s^2",
        "motor.config.phase_resistance": "Ohms",
        "motor.config.phase_inductance": "Henries",
        "motor.config.current_lim": "Amps",
        "motor.config.torque_lim": "N/m",
        "vbus_voltage": "Volts",
    }
}