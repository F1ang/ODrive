import Vue from 'vue';
import Vuex from 'vuex';
import TuningDashOld from "./assets/dashboards/Tuning_0_4_12.json";
import TuningDashNew from "./assets/dashboards/Tuning_0_5_1.json";
import * as socketio from "./comms/socketio";
import {filterBy, deleteBy } from "./lib/utils.js";
//import { v4 as uuidv4 } from "uuid";




Vue.use(Vuex);

export default new Vuex.Store({
    // state is the data for this app
    state: {
        // 可访问的ODrive设备集合
        odrives: Object,
        // ODrive配置列表
        odriveConfigs: Object,
        // ODrive参数集
        odriveParameters: Object,
        // ODrive函数列表
        odriveFunctions: Object,
        // 各轴
        axes: Array,
        // ODrive服务端地址
        odriveServerAddress: String,
        // 与服务器的连接是否已建立
        serverConnected: Boolean,
        // 各设备的连接状态
        ODrivesConnected: Object,
        // 服务端输出
        serverOutput: [],
        // 仪表盘
        dashboards: [
            {
                name: "Start",
                component: "Start",
            },
        ],
        // 采样开始时间
        timeSampleStart: 0,
        // 纳入采样的属性路径
        sampledProperties: [], // make this an object where the full path is a key and the value is the sampled var
        // 按属性路径保存的样本序列
        propSamples: { time: [] }, // {time: [time values], ...path: [path var values]}
        // 是否收到新采样数据
        newData: false,
        // 是否正在采样
        sampling: false,
        // 当前显示的仪表盘
        currentDash: "Start",
        // 是否已经处理首次设备连接
        firstConn: false,
        // 配置向导当前选中的电机
        wizardMotor: "odrive0",
    },
    // mutations are functions that change the data
    mutations: {
        // 选定配置向导操作的设备，state 为Vuex共享状态，odrive 表示本次操作的设备标识
        setWizardMotor(state, odrive) {
            // odrive is string, "odrive0" or "odriveN"
            state.wizardMotor = odrive;
        },
        // 切换当前仪表盘，state 为Vuex共享状态，dashName 表示仪表盘名称
        setDash(state, dashName) {
            state.currentDash = dashName;
        },
        // 设置ODrives，state 为Vuex共享状态，odrives 表示可访问的ODrive设备集合
        setOdrives(state, odrives) {
            state.odrives = odrives;
            if (state.firstConn == false) {
                // first time we're getting odrive data, add correct config page
                // 调谐仪表盘
                let TuningDash;
                if (state.odrives.odrive0.fw_version_minor.val == "5") {
                    TuningDash = TuningDashNew;
                }
                else if (state.odrives.odrive0.fw_version_minor.val == "4") {
                    TuningDash = TuningDashOld;
                }
                else {
                    TuningDash = TuningDashNew;
                }
                state.dashboards.push({
                    name: "Wizard",
                    component: "Wizard",
                });
                state.dashboards.push(TuningDash);
                // plots will have variables associated, add them to sampled variables list
                // 仪表盘中的图表配置
                for (const plot of TuningDash.plots) {
                    // 图表订阅的变量
                    for (const plotVar of plot.vars) {
                        //addsampledprop(path);
                        // 对象或文件的访问路径
                        let path = plotVar.path;
                        if (!(path in state.sampledProperties)) {
                            // 新路径
                            let newPath = path.split('.');
                            newPath.splice(0, 1);
                            state.sampledProperties.push(newPath.join('.'));
                            state.propSamples[newPath.join('.')] = [];
                        }
                        socketio.sendEvent({
                            type: 'sampledVarNames',
                            data: {
                                paths: state.sampledProperties
                            }
                        });
                    }
                }
            }
            state.firstConn = true;
        },
        // 设置ODrive配置列表，state 为Vuex共享状态，payload 表示有效载荷
        setOdriveConfigs(state, payload) {
            state.odriveConfigs['full'] = payload.full;
            state.odriveConfigs['functions'] = payload.functions;
            state.odriveConfigs['params'] = payload.params;
            state.odriveConfigs['writeAble'] = payload.writeAble;
            state.odriveConfigs['writeAbleNumeric'] = payload.writeAbleNumeric;
        },
        // 设置ODrives状态，state 为Vuex共享状态，obj 表示对象
        setODrivesStatus(state, obj) {
            // obj is {"odriveX": true/false}
            // 本次操作的设备标识
            for (const odrive of Object.keys(obj)){
                state.ODrivesConnected[odrive] = obj[odrive];
                console.log(state.ODrivesConnected);
            }
        },
        // 设置各轴，state 为Vuex共享状态，axes 表示各轴
        setAxes(state, axes) {
            state.axes = axes;
        },
        // 设置服务端地址，state 为Vuex共享状态，address 表示地址
        setServerAddress(state, address) {
            state.odriveServerAddress = address;
        },
        // 更新ODrive属性，state 为Vuex共享状态，payload 表示有效载荷
        updateOdriveProp(state, payload) {
            // need to use Vue.set!!!
            // payload is {path, value}
            // 
            // 创建嵌套对象，odrive 表示本次操作的设备标识，path 表示对象或文件的访问路径
            const createNestedObject = (odrive, path) => {
                // 参考
                let ref = odrive;
                // 键列表
                let keys = path.split('.');
                // 键
                for (const key of keys) {
                    ref = ref[key];
                }
                return ref;
            };
            // 数值
            let val = payload.val
            if (val == "Infinity") {
                val = Number.POSITIVE_INFINITY;
                console.log("val is infinity");
            }
            else if (val == "-Infinity") {
                val = Number.NEGATIVE_INFINITY;
            }
            Vue.set(createNestedObject(state.odrives, payload.path), "val", val);

        },
        // 添加已采样属性，state 为Vuex共享状态，path 表示对象或文件的访问路径
        addSampledProperty(state, path) {
            if (!(path in state.sampledProperties)) {
                // 新路径
                let newPath = path.split('.');
                newPath.splice(0, 1);
                state.sampledProperties.push(newPath.join('.'));
                state.propSamples[newPath.join('.')] = [];
            }
            socketio.sendEvent({
                type: 'sampledVarNames',
                data: {
                    paths: state.sampledProperties
                }
            });
        },
        // 移除已采样属性，state 为Vuex共享状态，path 表示对象或文件的访问路径
        removeSampledProperty(state, path) {
            // 新路径
            let newPath = path.split('.');
            newPath.splice(0, 1);
            // 索引
            const index = state.sampledProperties.indexOf(newPath.join('.'));
            if (index > -1) {
                state.sampledProperties.splice(index, 1);
            }
        },
        // 更新已采样属性，state 为Vuex共享状态，payload 表示有效载荷
        updateSampledProperty(state, payload) {
            // payload is object of paths and values
            // 对象或文件的访问路径
            for (const path of Object.keys(payload)) {
                state.propSamples[path].push(payload[path]);
                if (state.propSamples[path].length > 250) {
                    state.propSamples[path].splice(0, 1); // emulate circular buffer
                }
            }
            state.propSamples["time"].push((Date.now() - state.timeSampleStart) / 1000);
            if (state.propSamples["time"].length > 250) {
                state.propSamples["time"].splice(0, 1);
            }
            state.newData = true;
        },
        // 日志服务端消息，state 为Vuex共享状态，payload 表示有效载荷
        logServerMessage(state, payload) {
            // payload is string
            state.serverOutput.push(payload);
            // cut off to 1000 lines
            if (state.serverOutput.length > 1000) {
                state.serverOutput.splice(0,1);
            }
        },
        // 设置服务端状态，state 为Vuex共享状态，val 表示数值
        setServerStatus(state, val) {
            state.serverConnected = val;
        },
        // 移除控制从仪表盘，state 为Vuex共享状态，obj 表示对象
        removeCtrlFromDash(state, obj) {
            // obj is {dash: dashID, path: control path}
            // 仪表盘
            for (const dash of state.dashboards) {
                if (obj.dashID == dash.id) {
                    // 控制
                    for (const control of dash.controls) {
                        if (obj.path == control.path) {
                            dash.controls.splice(dash.controls.indexOf(control), 1);
                            break;
                        }
                    }
                    break;
                }
            }
        },
        // 移除动作从仪表盘，state 为Vuex共享状态，obj 表示对象
        removeActionFromDash(state, obj) {
            // obj is {dashID: dashID, actionID: action ID}
            // 仪表盘
            for (const dash of state.dashboards) {
                if (obj.dashID == dash.id) {
                    // 动作
                    for (const action of dash.actions) {
                        if (obj.actionID == action.id) {
                            dash.actions.splice(dash.actions.indexOf(action), 1);
                            break;
                        }
                    }
                    break;
                }
            }
        },
        // 移除绘制从仪表盘，state 为Vuex共享状态，obj 表示对象
        removePlotFromDash(state, obj) {
            // obj is {dashID: dash ID, plotID: plot ID}
            // 仪表盘
            for (const dash of state.dashboards) {
                if (obj.dashID == dash.id) {
                    // 仪表盘中的图表配置
                    for (const plot of dash.plots) {
                        if (obj.plotID == plot.name) {
                            dash.plots.splice(dash.plots.indexOf(plot), 1);
                            break;
                        }
                    }
                    break;
                }
            }
        },
        // 设置动作数值，state 为Vuex共享状态，obj 表示对象
        setActionVal(state, obj) {
            // obj is {dashID: dash ID, actionID: action ID, val: val}
            // 仪表盘
            for (const dash of state.dashboards) {
                if (obj.dashID == dash.id) {
                    // 动作
                    for (const action of dash.actions) {
                        if (obj.actionID == action.id) {
                            action.val = obj.val;
                            break;
                        }
                    }
                    break;
                }
            }
        },
    },
    // actions trigger mutations
    actions: {
        // 获取ODrives
        getOdrives() {
            socketio.sendEvent({
                type: 'getODrives',
            });
        },
        // 获取ODrive配置列表，context 表示上下文
        getOdriveConfigs(context) {
            // transform ODrive JSON
            // 树解析，odriveObj 为ODrive对象
            function treeParse(odriveObj) {
                // 返回值对象
                let retObj = {};
                // 键
                for (const key of Object.keys(odriveObj)) {
                    if (typeof odriveObj[key] === 'object' && odriveObj[key] !== null) {
                        // check if "val" is a valid key
                        if (Object.prototype.hasOwnProperty.call(odriveObj[key], "val")) {
                            // parse from string to a type that we care about
                            switch (odriveObj[key]["type"]) {
                                case "str": {
                                    // for handling infinity
                                    // 数值
                                    let val;
                                    if (odriveObj[key]["val"] == 'Infinity') {
                                        val = Number.POSITIVE_INFINITY;
                                    }
                                    else if (odriveObj[key]["val"] == '-Infinity') {
                                        val = Number.NEGATIVE_INFINITY;
                                    }
                                    retObj[key] = val;
                                    break;
                                }
                                case "float":
                                    retObj[key] = parseFloat(parseFloat(odriveObj[key]["val"]).toFixed(3));
                                    break;
                                case "int8":
                                case "int16":
                                case "int32":
                                case "int64":
                                case "uint8":
                                case "uint16":
                                case "uint32":
                                case "uint64":
                                    retObj[key] = parseInt(odriveObj[key]["val"]);
                                    break;
                                case "bool":
                                    retObj[key] = odriveObj[key]["val"] == 'True';
                                    break;
                                default:
                                    retObj[key] = odriveObj[key]["val"];
                            }
                        }
                        else {
                            retObj[key] = treeParse(odriveObj[key]);
                        }
                    }
                    else if (odriveObj[key] == "function") {
                        retObj[key] = "function";
                    }
                    else {
                        retObj[key] = odriveObj[key];
                    }
                }
                return retObj;
            }
            // full parameter tree
            // create object containing only ODrive functions
            // 全部树
            let fullTree = treeParse(context.state.odrives);
            // fcns 表示函数，o 表示属性树中待判断的节点
            let fcns = filterBy(fullTree, ((o) => o == "function"));
            // 属性树中待判断的节点
            deleteBy(fcns, ((o) => o.constructor == Object && Object.keys(o).length == 0));

            // create object containing only ODrive parameters
            // params 表示参数，o 表示属性树中待判断的节点
            let params = filterBy(fullTree, ((o) => o != "function" && typeof o != "object"));
            // 属性树中待判断的节点
            deleteBy(params, ((o) => o.constructor == Object && Object.keys(o).length == 0))

            // create object containing only ODrive parameters with write access
            // writeAble 表示写入可用，o 表示属性树中待判断的节点
            let writeAble = filterBy(context.state.odrives, ((o) => o['readonly'] == false));
            // 属性树中待判断的节点
            deleteBy(writeAble, ((o) => o.constructor == Object && Object.keys(o).length == 0))

            // create object of only ODrive parameters that are writeable and numeric
            // writeAbleNumeric 表示写入可用数值，o 表示属性树中待判断的节点
            let writeAbleNumeric = filterBy(context.state.odrives, ((o) => o['readonly'] == false && ['float', 'int', 'bool'].includes(o['type'])));
            // 属性树中待判断的节点
            deleteBy(writeAbleNumeric, ((o) => o.constructor == Object && Object.keys(o).length == 0))

            context.commit('setOdriveConfigs', {full: fullTree, 
                                                functions: fcns, 
                                                params: params, 
                                                writeAble: treeParse(writeAble),
                                                writeAbleNumeric: treeParse(writeAbleNumeric)});
        },
        // 获取各轴，context 表示上下文
        getAxes(context) {
            // 各轴
            let axes = [];
            //for each connected odrive, collect axes and display them
            // 本次操作的设备标识
            for (const odrive of Object.keys(context.state.odrives)) {
                if ('axis0' in context.state.odrives[odrive]) {
                    axes.push({
                        name: `${odrive}.axis0`,
                    });
                }
                if ('axis1' in context.state.odrives[odrive]) {
                    axes.push({
                        name: `${odrive}.axis1`,
                    });
                }
            }
            context.commit('setAxes', axes);
        },
        // 设置服务端地址，context 表示上下文，address 表示地址
        setServerAddress(context, address) {
            context.commit('setServerAddress', address);
            socketio.setUrl(address);
            socketio.addEventListener({
                type: "connect",
                // 回调函数
                callback: () => {
                    context.commit("setServerStatus", true);
                    console.log('connected to server');
                    //context.dispatch("getOdrives");
                    socketio.sendEvent({
                        type: "findODrives",
                    });
                }
            });
            socketio.addEventListener({
                type: "odrive-found",
                // 回调函数
                callback: () => {
                    console.log("odrive-found recieved from server");
                    context.dispatch("getOdrives");
                }
            })
            socketio.addEventListener({
                type: "disconnect",
                // 回调函数
                callback: () => {
                    context.commit("setServerStatus", false);
                    console.log('server disconnect');
                    socketio.closeSocket();
                    context.commit('setAxes', []);
                }
            });
            socketio.addEventListener({
                type: "sampledData",
                // 回调函数，message 表示消息
                callback: message => {
                    context.commit("updateSampledProperty", JSON.parse(message));
                }
            });
            socketio.addEventListener({
                type: "samplingEnabled",
                // 回调函数
                callback: () => {
                    socketio.sendEvent({
                        type: "startSampling"
                    });
                }
            });
            socketio.addEventListener({
                type: "odrives",
                // 回调函数，odrives 表示可访问的ODrive设备集合
                callback: odrives => {
                    context.commit('setOdrives', JSON.parse(odrives));
                    context.dispatch('getOdriveConfigs');
                    context.dispatch('getAxes');
                }
            });
            // getVal event gets sent to server, server emits ODriveProperty event with path and val of property
            socketio.addEventListener({
                type: "ODriveProperty",
                // 回调函数，retmsg 表示返回给界面的消息
                callback: retmsg => {
                    // retmsg is {path, val}
                    context.commit('updateOdriveProp', JSON.parse(retmsg));
                }
            });
            socketio.addEventListener({
                type: "odrive-disconnected",
                // 回调函数，odrive_name 表示设备名称
                callback: (odrive_name) => {
                    console.log(odrive_name + " disconnected");
                    //console.log("restarting server...");
                    //window.ipcRenderer.send('kill-server');
                    //window.ipcRenderer.send('start-server');
                    //context.dispatch('setServerAddress', context.state.odriveServerAddress);
                }
            });
            socketio.addEventListener({
                type: "odrives-status",
                // 回调函数，odrives_status 为ODrives状态
                callback: (odrives_status) => {
                    console.log("From odrives-status msg " + odrives_status);
                    context.commit('setODrivesStatus', JSON.parse(odrives_status));
                }
            });
        }
    }
})