<template>
  <div class="card">
    <button class="close-button" @click=deleteCtrl>X</button>
    <span class="ctrlName">{{name}}:</span>
    <div class="right">
      <select class="ctrl-enum" v-model="selected" @change="putVal">
          <option v-for="option in options" :key="option.value" :value="option.value">
              {{ option.text }}
          </option>
      </select>
    </div>
  </div>
</template>

<script>
import { getVal, getReadonly, putVal, fetchParam } from "../../lib/odrive_utils.js";

export default {
  name: "CtrlNumeric",
  //type checking here for properties
  props: {
    // 对象或文件的访问路径
    path: String,
    // 可访问的ODrive设备集合
    odrives: Object,
    // 仪表盘标识符
    dashID: String,
    // 选项
    options: Array,
  },
  // 返回组件实例的初始状态
  data() {
      return {
          // 选中项
          selected: undefined,
      }
  },
  computed: {
    // 值
    value: function () {
      // 键列表
      let keys = this.path.split('.');
      keys.shift();
      return parseFloat(getVal(keys.join('.')));
    },
    // 名称
    name: function () {
      // 键列表
      let keys = this.path.split(".");
      keys.shift();
      return keys.join(".");
    },
    // 写入访问
    writeAccess: function () {
      // 键列表
      let keys = this.path.split(".");
      keys.shift(); // don't need first key here
      return getReadonly(keys.join('.')) === false;
    },
  },
  watch: {
      // 值，newVal 表示更新后的值
      value: function(newVal) {
          this.selected = newVal;
      }
  },
  methods: {
    // 向设备写入控件指定的值，e 表示回调收到的事件或响应
    putVal: function (e) {
      // 键列表
      let keys = this.path.split('.');
      keys.shift();
      console.log("Calling putVal from CtrlEnum");
      putVal(keys.join('.'), parseFloat(e.target.value));
    },
    // 删除控制
    deleteCtrl: function() {
      // commit a mutation in the store with the relevant information
      this.$store.commit("removeCtrlFromDash", {dashID: this.dashID, path: this.path});
    },
  },
  // 创建
  created() {
      // update parameter value on component creation
      // 键列表
      let keys = this.path.split('.');
      keys.shift();
      fetchParam(keys.join('.'));
  
      this.selected = this.value;
      console.log(this.value);
  }
};
</script>

<style scoped>
.ctrlVal {
  font-weight: bold;
}

input {
  width: 5rem;
  font-family: inherit;
  border-style: none;
  border-bottom: 1px solid grey;
  text-align: center;
}

.right {
  display: flex;
  flex-direction: row;
  margin-left: auto;
}

.card {
  display: flex;
}

.ctrl-enum {
    border: none;
    border-bottom: 1px solid grey;
    background-color: var(--fg-color);
    text-align-last: right;
}
</style>