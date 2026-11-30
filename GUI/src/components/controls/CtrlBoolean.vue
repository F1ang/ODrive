<template>
  <div class="card">
    <button class="close-button" @click=deleteCtrl>X</button>
    <span class="ctrlName">{{name}}:</span>
    <div class="right">
      <span class="ctrlVal">{{value}}</span>
      <input
        class="ctrlInput"
        v-if="writeAccess"
        type="checkbox"
        :value="value"
        :checked="value"
        @click="putVal"
      />
    </div>
  </div>
</template>

<script>
import { getVal, getReadonly, putVal, fetchParam } from "../../lib/odrive_utils.js";

export default {
  name: "CtrlBoolean",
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
  data() {
    return {
    }
  },
  computed: {
    // 值
    value: function () {
      // 键列表
      let keys = this.path.split(".");
      keys.shift(); // don't need first key here
      return getVal(keys.join('.'));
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
      return getReadonly(keys.join('.')) == false;
    },
  },
  methods: {
    // 向设备写入控件指定的值，e 表示回调收到的事件或响应
    putVal: function (e) {
      // 键列表
      let keys = this.path.split('.');
      keys.shift();
      putVal(keys.join('.'), e.target.checked);
      fetchParam(keys.join('.'));
    },
    // 删除控制
    deleteCtrl: function() {
      // commit a mutation in the store with the relevant information
      this.$store.commit("removeCtrlFromDash", {dashID: this.dashID, path: this.path});
    }
  },
  // 创建
  created() {
    // update parameter value on component creation
    // 键列表
    let keys = this.path.split('.');
    keys.shift();
    fetchParam(keys.join('.'));
  }
};
</script>

<style scoped>
.ctrlVal {
  font-weight: bold;
}

.ctrlInput {
  margin-left: 10px;
}

.right {
  display: flex;
  flex-direction: row;
  margin-left: auto;
}

.card {
  display: flex;
}
</style>