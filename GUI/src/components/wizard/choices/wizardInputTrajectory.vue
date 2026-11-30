<template>
  <div class="card wizard-motor-custom wizard-choice" :class="{'choice-inactive': !allowed}">
    <div class="left">
      <span>Velocity limit =</span>
      <input type="number" v-on:change="setVelLimit" :placeholder="vel_limit" />
      <span>turns / s</span>
    </div>
    <div class="left">
      <span>Acceleration limit =</span>
      <input type="number" v-on:change="setAccelLimit" :placeholder="accel_limit" />
      <span>turns / s^2</span>
    </div>
    <div class="left">
      <span>Deceleration limit =</span>
      <input type="number" v-on:change="setDecelLimit" :placeholder="decel_limit" />
      <span>turns / s^2</span>
    </div>
    <div class="left">
      <span>Inertia =</span>
      <input type="number" v-on:change="setInertia" :placeholder="inertia" />
    </div>
    <span class="name">Trajectory Planner</span>
  </div>
</template>

<script>
import { getVal } from "../../../lib/odrive_utils.js"

export default {
  name: "wizardInputTrajectory",
  props: {
    // 数据
    data: Object,
    // 允许
    allowed: Boolean,
  },
  // 返回组件实例的初始状态
  data: function () {
    return {
      // 速度上限
      vel_limit: undefined,
      // 加速度限值
      accel_limit: undefined,
      // 减速度限值
      decel_limit: undefined,
      // 转动惯量
      inertia: undefined,
    };
  },
  // 创建
  created() {
    // get pre-existing values for trap_traj vel limit, accel, devel, and config.inertia
    this.vel_limit = getVal("odrive0." + this.data.axis + ".trap_traj.config.vel_limit");
    this.accel_limit = getVal("odrive0." + this.data.axis + ".trap_traj.config.accel_limit");
    this.decel_limit = getVal("odrive0." + this.data.axis + ".trap_traj.config.decel_limit");
    this.inertia = getVal("odrive0." + this.data.axis + ".controller.config.inertia");
  },
  methods: {
    // 发送配置
    sendConfig() {
      console.log("emitting choice event from limits page");
      // 配置桩函数
      let configStub = undefined;
      if (this.data.axis == "axis0") {
        configStub = {
          axis0: {
            controller: {
              config: {
                inertia: this.inertia,
              },
            },
            trap_traj: {
              config: {
                vel_limit: this.vel_limit,
                accel_limit: this.accel_limit,
                decel_limit: this.decel_limit,
              },
            },
          },
        };
      } else if (this.data.axis == "axis1") {
        configStub = {
          axis1: {
            controller: {
              config: {
                inertia: this.inertia,
              },
            },
            trap_traj: {
              config: {
                vel_limit: this.vel_limit,
                accel_limit: this.accel_limit,
                decel_limit: this.decel_limit,
              },
            },
          },
        };
      }
      this.$emit("choice", {
        choice: "Trapezoidal trajectory " + this.data.axis,
        configStub: configStub,
        hooks: [],
      });
    },
    // 设置速度限值，e 表示回调收到的事件或响应
    setVelLimit(e) {
      this.vel_limit = parseFloat(e.target.value);
      this.sendConfig();
    },
    // 设置加速度限值，e 表示回调收到的事件或响应
    setAccelLimit(e) {
      this.accel_limit = parseFloat(e.target.value);
      this.sendConfig();
    },
    // 设置减速度限值，e 表示回调收到的事件或响应
    setDecelLimit(e) {
      this.decel_limit = parseFloat(e.target.value);
      this.sendConfig();
    },
    // 设置转动惯量，e 表示回调收到的事件或响应
    setInertia(e) {
      this.inertia = parseFloat(e.target.value);
      this.sendConfig();
    },
  },
};
</script>

<style scoped>
.wizard-choice {
  display: flex;
  flex-direction: column;
  margin: 2rem;
}
.left {
  margin-left: auto;
}

.name {
  margin-top: auto;
}

input {
  width: 5rem;
  font-family: inherit;
  border-style: none;
  border-bottom: 1px solid grey;
  text-align: center;
  background-color: transparent;
}

input::-webkit-outer-spin-button,
input::-webkit-inner-spin-button {
  /* display: none; <- Crashes Chrome on hover */
  -webkit-appearance: none;
  margin: 0; /* <-- Apparently some margin are still there even though it's hidden */
}

input[type="number"] {
  -moz-appearance: textfield; /* Firefox */
}

.measure-button {
  margin-top: 2rem;
}

.measure-button:active {
  background-color: var(--bg-color);
}

.name {
  text-align: center;
}
</style>