<template>
  <div class="card">
    <div>
      <button class="close-button" @click=deleteCtrl>X</button>
      <span class="ctrlName">{{name}}</span>
    </div>
    <div class="slider-container">
      <input :value="displayMin" :placeholder="displayMin" v-on:change="setMin"/>
      <!-- <vue-slider v-model="value" :min="min" :max="max" :interval="interval" /> -->
      <vue-slider v-model="value" :data="data" :adsorb="true" @change="putVal"/>
      <input :value="displayMax" :placeholder="displayMax" v-on:change="setMax" />
    </div>
  </div>
</template>

<script>
import VueSlider from "vue-slider-component";
import "vue-slider-component/theme/default.css";
import { getVal, putVal, parseMath } from "../../lib/odrive_utils.js";
import { numberDisplay } from "../../lib/utils.js";

export default {
  name: "CtrlSlider",
  components: {
    VueSlider,
  },
  //type checking here for properties
  props: {
    // 对象或文件的访问路径
    path: String,
    // 可访问的ODrive设备集合
    odrives: Object,
    // 仪表盘标识符
    dashID: String,
  },
  // 返回组件实例的初始状态
  data: function () {
    return {
      // 值
      value: 0,
      // 最小
      min: 0,
      // 最大
      max: 1,
      // 数据
      data: []
    };
  },
  computed: {
    // 名称
    name: function () {
      // 键列表
      let keys = this.path.split(".");
      keys.shift();
      return keys.join(".");
    },
    // 间隔
    interval: function () {
      return (this.max - this.min) / 100;
    },
    // 滑块数据
    sliderData: function () {
      // 间隔
      let interval = (this.max - this.min) / 100;
      // 元素下标
      return Array.from(Array(101), (_, i) => this.min + interval * i);
    },
    // 显示最小
    displayMin() {
      return numberDisplay(this.min);
    },
    // 显示最大
    displayMax() {
      return numberDisplay(this.max);
    }
  },
  methods: {
    // 向设备写入控件指定的值，value 表示值
    putVal: function (value) {
      console.log(value);
      // 键列表
      let keys = this.path.split(".");
      keys.shift();
      putVal(keys.join('.'), value);
    },
    // 设置最小，e 表示回调收到的事件或响应
    setMin: function (e) {
      // 最小
      let min = parseMath(e.target.value);
      if (min < this.max) {
        this.min = min;
        // 元素下标
        this.data = Array.from(Array(101), (_, i) => this.min + (this.max-this.min) / 100 * i);
        this.value = this.findNearest(this.data, this.value);
      }
    },
    // 设置最大，e 表示回调收到的事件或响应
    setMax: function (e) {
      // 最大
      let max = parseMath(e.target.value);
      if (max > this.min) {
        this.max = max;
        // 元素下标
        this.data = Array.from(Array(101), (_, i) => this.min + (this.max-this.min) / 100 * i);
        this.value = this.findNearest(this.data, this.value);
      }
    },
    // 删除控制
    deleteCtrl: function() {
      // commit a mutation in the store with the relevant information
      this.$store.commit("removeCtrlFromDash", {dashID: this.dashID, path: this.path});
    },
    // 查找最近，data 表示数据，value 表示值
    findNearest(data, value) {
      // find item in data closest to value
      // 差值
      let diff = Number.POSITIVE_INFINITY;
      // 返回值数值
      let retVal = value;
      // 数值
      for (const val of data) {
        if (Math.abs(val - value) < diff) {
          diff = Math.abs(val - value);
          retVal = val;
        }
      }
      return retVal;
    }
  },
  // 组件挂载后执行初始化
  mounted() {
    // 初始化数值
    let initVal = () => {
      // 键列表
      let keys = this.path.split(".");
      keys.shift(); // don't need first key here
      return parseFloat(getVal(keys.join('.')));
    };
    this.value = initVal();
    this.max = this.value * 4;
    this.min = this.value / 4;
    // 元素下标
    this.data = Array.from(Array(101), (_, i) => this.min + (this.max-this.min) / 100 * i);
  },
};
</script>

<style scoped>
.ctrlVal {
  font-weight: bold;
}

.slider-container {
  display: flex;
  flex-direction: row;
  margin-top: 0.4rem;
}

.vue-slider {
  flex-grow: 3;
  margin-left: 0.4rem;
  margin-right: 0.4rem;
  z-index: 0;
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

input[type=number] {
    -moz-appearance:textfield; /* Firefox */
}
</style>