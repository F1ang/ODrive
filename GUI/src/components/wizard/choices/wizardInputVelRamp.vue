<template>
  <div class="card wizard-motor-custom wizard-choice" :class="{'choice-inactive': !allowed}">
    <div class="left">
      <span>Velocity ramp rate =</span>
      <input type="number" v-on:change="setRampRate" :placeholder="vel_ramp_rate" />
      <span>turns / s^2</span>
    </div>
    <span class="name">Ramped Velocity Input Mode</span>
  </div>
</template>

<script>
import odriveEnums from "../../../assets/odriveEnums.json";
import { getVal } from "../../../lib/odrive_utils.js"

export default {
  name: "wizardInputVelRamp",
  props: {
    // 数据
    data: Object,
    // 允许
    allowed: Boolean,
  },
  // 返回组件实例的初始状态
  data: function () {
    return {
      // 速度斜坡每秒允许的变化量
      vel_ramp_rate: undefined,
    };
  },
  // 创建
  created() {
    // 对象或文件的访问路径
    let path = "odrive0." + this.data.axis + ".controller.config.vel_ramp_rate";
    this.vel_ramp_rate = parseFloat(getVal(path));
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
                vel_ramp_rate: this.vel_ramp_rate,
                input_mode: odriveEnums.INPUT_MODE_VEL_RAMP,
              },
            },
          },
        };
      } else if (this.data.axis == "axis1") {
        configStub = {
          axis1: {
            controller: {
              config: {
                vel_ramp_rate: this.vel_ramp_rate,
                input_mode: odriveEnums.INPUT_MODE_VEL_RAMP,
              },
            },
          },
        };
      }
      this.$emit("choice", {
        choice: "Velocity ramp " + this.data.axis,
        configStub: configStub,
        hooks: [],
      });
    },
    // 设置斜坡速率，e 表示回调收到的事件或响应
    setRampRate(e) {
      this.vel_ramp_rate = parseFloat(e.target.value);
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