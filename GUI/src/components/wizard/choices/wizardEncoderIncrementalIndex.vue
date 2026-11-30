<template>
  <div class="card wizard-choice" :class="{ 'choice-inactive': !allowed }">
    <div class="left">
      <span>counts per revolution = </span>
      <input v-on:change="setCPR" placeholder="Change Me!" :value="cpr" />
    </div>
    <span class="name">Incremental Encoder with Index</span>
  </div>
</template>

<script>
import odriveEnums from "../../../assets/odriveEnums.json";
import { parseMath } from "../../../lib/odrive_utils.js";

export default {
  name: "wizardEncoderIncremental",
  props: {
    // 数据
    data: Object,
    // 允许
    allowed: Boolean,
  },
  // 返回组件实例的初始状态
  data: function () {
    return {
      // 每转计数设置
      cpr_set: false,
      // 每转计数
      cpr: undefined,
    };
  },
  methods: {
    // 设置每转计数，e 表示回调收到的事件或响应
    setCPR(e) {
      // 数值
      let val = parseMath(e.target.value);
      if (val !== false) {
        this.cpr = val;
        // 配置桩函数
        let configStub = undefined;
        if (this.data.axis == "axis0") {
          configStub = {
            axis0: {
              encoder: {
                config: {
                  cpr: this.cpr,
                  use_index: true,
                  mode: odriveEnums.ENCODER_MODE_INCREMENTAL,
                },
              },
            },
          };
        } else if (this.data.axis == "axis1") {
          configStub = {
            axis1: {
              encoder: {
                config: {
                  cpr: this.cpr,
                  use_index: true,
                  mode: odriveEnums.ENCODER_MODE_INCREMENTAL,
                },
              },
            },
          };
        }
        this.$emit("choice", {
          choice: "IncrementalIndex",
          configStub: configStub,
          hooks: [],
        });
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
</style>