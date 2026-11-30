<template>
  <div class="card" :class="{'choice-inactive': !allowed}">
    <div class="diff" v-for="diff in configDiffs" :key="diff.path">
      <span class="diff-path">{{diff.path}}: </span>
      <span class="diff-old">{{diffRepresentation(diff.path,diff.oldVal)}}</span>
      <span class="diff-seperator"> ⮕ </span>
      <span :class="{'diff-new': diff.oldVal != diff.newVal, 'diff-same': diff.oldVal == diff.newVal}">{{diffRepresentation(diff.path,diff.newVal)}}</span>
    </div>
    <button class="wizard-button card" @click="applyConfig">Apply</button>
  </div>
</template>

<script>
import { enumVars } from "../../../assets/wizard/wizard.js";
import { putVal, fetchParam } from "../../../lib/odrive_utils.js"

export default {
  name: "wizardEnd",
  props: {
    // 配置
    config: Object,
    // 轴
    axis: String,
    // 允许
    allowed: Boolean,
    // actual odrive config is in this.$store (Vuex store)
  },
  // 返回组件实例的初始状态
  data: function() {
    return {
      // 配置差值
      configDiffs: [], // array of objects {path, oldval, newval}
      // 扁平路径
      flatpaths: [],
      // 对象或文件的访问路径
      path: [],
    }
  },
  // 创建
  created() {
    // flatten config tree into array of full variable paths
    this.pathFromTree(this.config);
    //for (const path of this.flatpaths){
    //  console.log(path);
    //}
    // 对象或文件的访问路径
    for (const path of this.flatpaths) {
      // ODrive对象
      let odrvObj = this.$store.state.odrives.odrive0;
      // 配置对象
      let configObj = this.config;
      // 键
      for (const key of path.split('.')){
        odrvObj = odrvObj[key];
        configObj = configObj[key];
      }
      if (configObj != null) {
        console.log("oldVal is " + odrvObj["val"] + " path is " + path);
        if (Number.isInteger(parseFloat(odrvObj["val"]))){
          this.configDiffs.push({path: path, oldVal: parseFloat(odrvObj["val"]), newVal: configObj});
        }
        else if (typeof configObj == 'boolean'){
          this.configDiffs.push({path: path, oldVal: odrvObj["val"] == "True" || odrvObj["val"] == true, newVal: configObj});
        }
        else {
          this.configDiffs.push({path: path, oldVal: parseFloat(odrvObj["val"]), newVal: configObj});
        }
      }
    }
  },
  methods: {
    // 路径从树，tree 表示树
    pathFromTree(tree){
      // array path
      // 键
      for (const key of Object.keys(tree)) {
        this.path.push(key);
        if (tree[key] != null && typeof tree[key] == "object") {
          this.pathFromTree(tree[key]);
        }
        else {
          this.flatpaths.push(this.path.join('.'));
        }
        this.path.pop();
      }
    },
    // 应用配置
    applyConfig(){
      // flatpaths will already be populated at this point
      // 差值
      for (const diff of this.configDiffs) {
        putVal("odrive0." + diff.path, diff.newVal);
        fetchParam("odrive0." + diff.path);
        console.log("applying " + diff.newVal + " to " + diff.path);
      }
    },
    // 差值表示形式，path 表示对象或文件的访问路径，val 表示数值
    diffRepresentation(path, val) {
      // for the diff view, check if the path indicates that a value is an Enum and return enum string
      // otherwise, just the numeric value
      // 键列表
      let keys = path.split('.');
      // 返回值
      let retval;
      if (Object.keys(enumVars).includes(keys[keys.length - 1])) {
        retval = enumVars[keys[keys.length-1]][val];
      }
      else if (!Number.isInteger(val) && typeof val != 'boolean') {
        retval = parseFloat(val).toExponential(3);
      }
      else {
        retval = val;
      }
      return retval;
    }
  }
}
</script>

<style scoped>
.diff {
  text-align: left;
}

.diff-path {
  font-family: "Roboto Mono", monospace;
}

.diff-old {
  font-weight: bold;
}

.diff-new {
  font-weight: bold;
  color: green;
}

.diff-same {
  font-weight: bold;
  color: blue;
}

.wizard-button:active {
  background-color: var(--bg-color);
}
</style>