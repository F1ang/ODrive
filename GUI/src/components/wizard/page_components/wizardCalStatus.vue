<template>
  <div class="cal-message"
    v-tooltip.top="{
            content: data.tooltip,
            class: 'tooltip-custom tooltip-other-custom fade-in',
            delay: 0,
            visible: !calStatus,
          }"
  >{{message}}</div>
</template>

<script>
export default {
  name: "wizardCalStatus",
  props: {
    // 数据
    data: Object,
    // 校准状态
    calStatus: Boolean,
  },
  computed: {
    // 消息
    message() {
      // 返回给界面的消息
      let retmsg = "";
      if (this.calStatus == true) {
        retmsg = this.data.success;
      } else if (this.calStatus == false) {
        retmsg = this.data.failure;
      }
      return retmsg;
    },
  },
};
</script>

<style scoped>
.cal-message {
    margin-top: auto;
    margin-bottom: auto;
}
</style>