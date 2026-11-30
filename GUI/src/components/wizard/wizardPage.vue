<template>
  <!-- render a list of choices horizontally in cards -->
  <div class="wizard-page card">
    <div class="wizard-title">{{title}}</div>
    <div class="wizard-choices">
      <!--
      <wizardChoice
        v-on:click.native="selectedChoice=choice.text;$emit('choice', {title: title, choice: choice.text, configStub: choice.configStub, hooks: choice.hooks})"
      />
      -->
      <template v-for="choice in choices">
        <component
          :class="{chosen: selectedChoice == choice.title, unchosen: selectedChoice != choice.title, inactive: !requirementsMet(choice.requirements, config)}"
          :is="choice.component"
          :data="choice.data"
          :config="config"
          :axis="axis"
          :title="choice.title"
          :selected="selectedChoice == choice.title"
          :hooks="choice.hooks"
          :allowed="requirementsMet(choice.requirements, config)"
          v-tooltip.top="{
            content: requirementsMet(choice.requirements, config) ? choice.tooltip : choice.altTooltip,
            class: 'tooltip-custom tooltip-other-custom fade-in',
            delay: 0,
            visible: choice.tooltip!=null,
          }"
          :key="choice.title"
          v-on:click.native="choiceHandler(choice)"
          v-on:choice="handleCustomChoice"
          v-on:undo-choice="undoChoice"
        />
      </template>
    </div>
    <div class="page-components">
      <template v-for="pageComponent in pageComponents">
        <component
          :is="pageComponent.component"
          :data="pageComponent.data"
          :key="pageComponent.id"
          :calibrating="calibrating"
          :calStatus="calStatus"
          v-on:page-comp-event="pageCompEvent"
        />
      </template>
    </div>
  </div>
</template>

<script>
import wizardChoice from "./choices/wizardChoice.vue";
import wizardMisc from "./choices/wizardMisc.vue";
import wizardMotor from "./choices/wizardMotor.vue";
import wizardEncoderIncremental from "./choices/wizardEncoderIncremental.vue";
import wizardEncoderIncrementalIndex from "./choices/wizardEncoderIncrementalIndex.vue";
import wizardEnd from "./choices/wizardEnd.vue";
import wizardMotorCal from "./page_components/wizardMotorCal.vue";
import wizardEncoderCal from "./page_components/wizardEncoderCal.vue";
import wizardCalStatus from "./page_components/wizardCalStatus.vue";
import wizardBrake from "./choices/wizardBrake.vue";
import wizardInputFiltered from "./choices/wizardInputFiltered.vue";
import wizardInputVelRamp from "./choices/wizardInputVelRamp.vue";
import wizardInputTrajectory from "./choices/wizardInputTrajectory.vue";

export default {
  name: "wizardPage",
  props: {
    // 选项
    choices: Array,
    // 标题
    title: String,
    // 自定义组件
    customComponents: Array,
    // 轴
    axis: String,
    // 配置
    config: Object,
    // 页面组件
    pageComponents: Array,
    // 是否正在执行校准
    calibrating: Boolean,
    // 校准状态
    calStatus: Boolean,
  },
  components: {
    wizardChoice,
    wizardMisc,
    wizardMotor,
    wizardEncoderIncremental,
    wizardEncoderIncrementalIndex,
    wizardEnd,
    wizardMotorCal,
    wizardEncoderCal,
    wizardCalStatus,
    wizardBrake,
    wizardInputFiltered,
    wizardInputVelRamp,
    wizardInputTrajectory,
  },
  // 返回组件实例的初始状态
  data: function () {
    return {
      // 选中项选项
      selectedChoice: undefined,
    };
  },
  methods: {
    // 句柄自定义选项，e 表示回调收到的事件或响应
    handleCustomChoice(e) {
      console.log(e);
      this.$emit("choice", e);
    },
    // 撤销选项，e 表示回调收到的事件或响应
    undoChoice(e) {
      this.$emit("undo-choice",e);
    },
    // 页面组件事件，e 表示回调收到的事件或响应
    pageCompEvent(e) {
      this.$emit("page-comp-event", e);
    },
    // 要求Met，reqs 表示请求列表，wizardConfig 表示配置向导配置
    requirementsMet(reqs, wizardConfig){
      // 请求列表Met
      let reqsMet = true;
      // 待调用的函数
      for (const fn of reqs) {
        reqsMet = reqsMet && fn(wizardConfig);
      }
      return reqsMet;
    },
    // 选项处理函数，choice 表示选项
    choiceHandler(choice) {
      console.log(choice.title);
      if (this.selectedChoice == choice.title) {
        // undo selection
        this.selectedChoice = undefined;
      }
      else if (this.requirementsMet(choice.requirements, this.config)){
        this.selectedChoice = choice.title;
      }
    }
  },
};
</script>

<style>
.wizard-page {
  display: flex;
  flex-direction: column;
  text-align: center;
}

.wizard-choices {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
}

.page-components {
  display: flex;
  flex-direction: row;
  justify-content: center;
}

.chosen {
  border: 2px solid black;
}

.unchosen {
  border: 2px solid transparent;
}

.inactive {
  background-color: var(--bg-color);
}

.wizard-title {
  font-weight: bold;
}

.vue-tooltip.tooltip-custom {
  background-color: lightyellow; /* var(--fg-color); */
  border-radius: 0px;
  box-shadow: 0 4px 8px 0 rgba(0, 0, 0, 0.4);
  font-family: "Roboto", sans-serif;
  color: black;
}

.vue-tooltip.tooltip-custom .tooltip-arrow {
  display: none;
}

.vue-tooltip.fade-in {
  opacity: 0;
  animation: fadeIn ease 0.25s;
  animation-fill-mode: both;
}

@keyframes fadeIn {
  from {
    opacity: 0;
  }
  to {
    opacity: 1;
  }
}
</style>