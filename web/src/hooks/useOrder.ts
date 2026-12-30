import { useState } from 'react';

// Answers count in the order of their questions. One that was asked before an
// answer that is here already, or before forget(), comes too late: take()
// says no to it.
export function createOrder() {
  let asked = 0;
  let taken = 0;
  return {
    ask: () => ++asked,
    take(question: number) {
      if (question <= taken) return false;
      taken = question;
      return true;
    },
    forget() {
      taken = asked;
    }
  };
}
export const useOrder = () => useState(createOrder)[0];
