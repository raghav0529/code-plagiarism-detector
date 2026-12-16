import java.util.Scanner;

public class Main {
    public static void main(String[] args) {
        Scanner in = new Scanner(System.in);
        int n = in.nextInt();
        int[] marks = new int[n];
        for (int i = 0; i < n; i++) {
            marks[i] = in.nextInt();
        }
        report(marks);
    }

    // My own solution

    static void report(int[] marks) {
        System.out.println("Average: " + findMean(marks));
        System.out.println("Highest: " + topScore(marks));
        int okCount = 0;
        for (int i = 0; i < marks.length; i++) {
            if (letterFor(marks[i]) != 'F') {
                okCount++;
            }
            System.out.println(marks[i] + " " + letterFor(marks[i]));
        }
        System.out.println("Passed: " + okCount);
    }

    static double findMean(int[] marks) {
        int runningSum = 0;
        for (int i = 0; i < marks.length; i++) {
            runningSum = runningSum + marks[i];
        }
        if (marks.length == 0) {
            return 0;
        }
        return (double) runningSum / marks.length;
    }

    static int topScore(int[] marks) {
        int winner = 0;
        for (int i = 0; i < marks.length; i++) {
            if (marks[i] > winner) {
                winner = marks[i];
            }
        }
        return winner;
    }

    static char letterFor(int mark) {
        if (mark >= 80) {
            return 'A';
        } else if (mark >= 60) {
            return 'B';
        } else if (mark >= 40) {
            return 'C';
        }
        return 'F';
    }
}
