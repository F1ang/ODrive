<template>
  <div
    class="card wizard-motor-custom wizard-choice"
    :class="{ 'choice-inactive': !allowed }"
  >
    <div class="left">
      <span>Motor Velocity Limit =</span>
      <input
        v-on:change="setVelocityLimit"
        :placeholder="velocityLimit"
        :value="vel_limit"
      />
      <span class="unit">[{{ velUnit }}]</span>
    </div>
    <div class="left">
      <span>Motor Current Limit =</span>
      <input
        v-on:change="setCurrentLimit"
        :placeholder="currentLimit"
        :value="current_lim"
      />
      <span class="unit">[Amps]</span>
    </div>
  </div>
</template>

<script>
import { getVal, getUnit, parseMath } from "../../../lib/odrive_utils.js";

export default {
  name: "wizardMisc",
  props: {
    // 数据
    data: Object,
    // 允许
    allowed: Boolean,
  },
  // 返回组件实例的初始状态
  data: function () {
    return {
      // 电流限值
      current_lim: undefined,
      // 速度上限
      vel_limit: undefined,
      // 速度设置
      vel_set: false,
      // 电流设置
      current_set: false,
    };
  },
  computed: {
    // 速度限值
    velocityLimit: function () {
      // 对象或文件的访问路径
      let path = "odrive0." + this.data.axis + ".controller.config.vel_limit";
      return parseFloat(getVal(path));
    },
    // 电流限值
    currentLimit: function () {
      // 对象或文件的访问路径
      let path = "odrive0." + this.data.axis + ".motor.config.current_lim";
      return parseFloat(getVal(path));
    },
    // 速度单位
    velUnit() {
      // 对象或文件的访问路径
      let path = "odrive0." + this.data.axis + ".controller.config.vel_limit";
      return getUnit(this.$store.state.odrives.odrive0, path);
    },
  },
  methods: {
    // 发送配置
    sendConfig() {
      if (this.vel_set == true && this.current_set == true) {
        console.log("emitting choice event from limits page");
        // 配置桩函数
        let configStub = undefined;
        if (this.data.axis == "axis0") {
          configStub = {
            axis0: {
              controller: {
                config: {
                  vel_limit: this.vel_limit,
                },
              },
              motor: {
                config: {
                  current_lim: this.current_lim,
                },
              },
            },
          };
        } else if (this.data.axis == "axis1") {
          configStub = {
            axis1: {
              controller: {
                config: {
                  vel_limit: this.vel_limit,
                },
              },
              motor: {
                config: {
                  current_lim: this.current_lim,
                },
              },
            },
          };
        }
        this.$emit("choice", {
          choice: "Misc " + this.data.axis,
          configStub: configStub,
          hooks: [],
        });
      }
    },
    // 设置速度限值，e 表示回调收到的事件或响应
    setVelocityLimit(e) {
      // 数值
      let val = parseMath(e.target.value);
      if (val !== false) {
        this.vel_limit = parseFloat(e.target.value);
        this.vel_set = true;
        this.sendConfig();
      }
    },
    // 设置电流限值，e 表示回调收到的事件或响应
    setCurrentLimit(e) {
      // 数值
      let val = parseMath(e.target.value);
      if (val !== false) {
        this.current_lim = parseFloat(e.target.value);
        this.current_set = true;
        this.sendConfig();
      }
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
  margin-right: auto;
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

.unit {
  font-family: "Roboto Mono", monospace;
}
</style>