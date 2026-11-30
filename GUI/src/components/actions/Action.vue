<template>
  <div class="card action-card">
    <button class="close-button" @click=deleteAction>X</button>
    <span class="ctrlName">{{shortPath}}:</span>
    <div class="right">
      <input v-on:change="newVal" :placeholder="initVal" :value="valueDisplay" spellcheck="false"/>
      <button class="action-button close-button" @click="putVal">Send</button>
    </div>
  </div>
</template>

<script>
import { putVal, parseMath } from "../../lib/odrive_utils.js";
import { numberDisplay } from "../../lib/utils.js"

export default {
  name: "Action",
  props: {
    // 标识符
    id: String,
    // 对象或文件的访问路径
    path: String,
    // 初始化数值
    initVal: Number,
    // 仪表盘标识符
    dashID: String
  },
  // 返回组件实例的初始状态
  data: function () {
    return {
      // 值
      value: 0,
    };
  },
  // 组件挂载后执行初始化
  mounted() {
    if (this.initVal !== undefined) {
      this.value = this.initVal;
    }
  },
  computed: {
    // 去除设备前缀后的属性路径
    shortPath() {
      // 键列表
      let keys = this.path.split('.');
      keys.shift();
      return keys.join('.');
    },
    // 格式化用于显示的属性值
    valueDisplay() {
      return numberDisplay(this.value);
    }
  },
  methods: {
    // 更新后的值，e 表示回调收到的事件或响应
    newVal: function (e) {
      // 数值
      let val = parseMath(e.target.value);
      if (val !== false) {
        this.value = val;
        console.log("input = " + e.target.value + ", val = " + this.value);
        this.$store.commit("setActionVal", {dashID: this.dashID, actionID: this.id, val: this.value});
      }
    },
    // 向设备写入控件指定的值
    putVal: function () {
      // 键列表
      let keys = this.path.split(".");
      keys.shift();
      console.log('path = ' + keys.join('.') + ", val = " + this.value);
      putVal(keys.join('.'), this.value);
    },
    // 删除动作
    deleteAction: function() {
      // commit a mutation to remove this action from the dashboard
      this.$store.commit("removeActionFromDash", {dashID: this.dashID, actionID: this.id});
    }
  },
};
</script>

<style scoped>
input {
  border-style: none;
  border-bottom: 1px solid grey;
  width: 5rem;
  margin-left: 0.5rem;
  margin-right: 0.5rem;
  text-align: center;
}

.action-card {
    display: flex;
    /* border: 1px solid lightcoral; */
    box-sizing: border-box;
}

.action-button {
    margin-right: 0;
}

.right {
    margin-left: auto;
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