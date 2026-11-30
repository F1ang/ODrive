<template>
  <!-- single choice for a wizard page -->
  <div class="wizard-choice card" :class="{'choice-inactive': !allowed}">
    <img v-if="data.imageURL != null" :alt="title" :src="data.imageURL" />
    {{ title }}
  </div>
</template>

<script>
export default {
  name: "wizardChoice",
  props: {
    // 数据
    data: Object,
    // 选中项
    selected: Boolean,
    // 标题
    title: String,
    // 配置选项生效时执行的回调列表
    hooks: Array,
    // 允许
    allowed: Boolean,
  },
  // 返回组件实例的初始状态
  data() {
    return {
      // 原有选中项
      oldSelected: undefined,
    }
  },
  watch: {
    // 选中项，newVal 表示更新后的值
    selected(newVal) {
      if (newVal == true) {
        // emit choice event
        this.$emit('choice', {choice: this.title, configStub: this.data.configStub, hooks: this.hooks});
      }
      if (this.oldSelected == true && newVal == false){
        console.log("emitting undo-choice");
        this.$emit('undo-choice', {choice: this.title, configStub: this.data.configStub, hooks: this.hooks})
      }
      this.oldSelected = newVal;
    }
  }
};
</script>

<style scoped>
.wizard-choice {
  text-align: center;
  display: flex;
  flex-direction: column;
  margin: 2rem;
}

.inactive {
  background-color: var(--bg-color);
}

img {
  padding: 0px;
  margin: auto;
}
</style>